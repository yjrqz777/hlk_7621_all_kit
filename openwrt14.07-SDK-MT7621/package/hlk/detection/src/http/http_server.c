#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <string.h>
#include <sys/socket.h>
#include <pthread.h>
#include <stdlib.h>     
#include <dirent.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <errno.h>
#include <limits.h>
#include<sys/types.h>
#include<sys/wait.h>
#include <arpa/inet.h>

#include <netdb.h>
#include <net/if.h>
#include <arpa/inet.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/prctl.h>
#include <sys/file.h>

#include "led.h"
#include "hilink.h"
#include "http_server.h"
#include "common.h"
#include "hlk_timer.h"
#include <setjmp.h>
#include "hilink.h"
#include "factory.h"
#include "ping.h"


struct list_head cJSON_list;
struct list_head cJSON_wifiscan_list;

struct http_method opmethod[] = 
{
	{"download", download_method},
	{"listfile", listfile_method},
	{"readblock", readblock_method},
	{"writeblock", writeblock_method},
	{"rename", rename_method},
	{"processbar", processbar_method}, 
	{"getdeviceid", getdeviceid_method},
	{"delFile", delfile_method}, 
	{"WiFiScan", wifiscan_method},
	{"WiFiSet", wifiset_method},
	{"getVersion", getversion_method},
	{"softwareUpdate", update_method},
	{"UpdateQuery", UpdateQuery_method},
	{"reboot", reboot_method},
	{"default", default_method},
};

int bind_sock = 0;

char g_mount_point[256] = {0};
char g_file_system_type[256] = {0};

enum led_ctrl_pri led_pri = LED_PRI_HTTPSERVER;

int g_update_time = 0;

struct timeval g_tv;
unsigned long g_time_start, g_time_stop;
unsigned long g_time1, g_time2, g_time3, g_time4, g_time5, g_time6;
int http_run;

int server_ip = 0;
static sigjmp_buf jmpbuf;

char *factory_server = NULL;

/***************************
检查点读笔设备是否已经连接到USB且 已经挂载到/media/sda1
/dev/sda1 /media/sda1 vfat rw,relatime,fmask=0000,dmask=0000,allow_utime=0022,codepage=cp437,iocharset=iso8859-1,shortname=mixed,errors=remount-ro 0 0
***************************/
int CheckReadPen(char *point, char *type)
{
	FILE * fp = NULL;
	char buf[1024];
	char *ptr;
	char *mount_point = NULL;
	char *file_system_type = NULL;
	char *device = NULL;

	#ifdef TEST
	strcpy(point, "/");
	strcpy(type, "testfs");
	return 0;
	#endif

	fp = fopen("/proc/mounts", "r");
	if (fp == NULL) {
		debug_log(DEBUG_ERROR, "open /proc/mounts failed.\n");
		exit(5);
		return -Error_Unknown;
	}

	while (1) { 
		ptr = fgets(buf, 1024, fp);
		if (NULL == ptr) {
			break;
		}
		//debug_log(DEBUG_NOISE, "Debug mount %s\n", ptr);
		if ( (device = strstr(ptr, READ_PEN_DEVICE)) != NULL) {
			//1. 获取挂载点
			
			ptr = strchr(device, ' ');
			if (NULL == ptr) {
				//错误处理
			}
			*ptr = '\0';
			
			mount_point = device + strlen(device) + 1;
			ptr = strchr(mount_point, ' ');
			if (NULL == ptr) {
				//错误处理
			}
			*ptr = '\0';
			
			//debug_log(DEBUG_NOISE, "mount point :%s\n", mount_point);
			//2. 获取挂载文件系统类型
			file_system_type = mount_point + strlen(mount_point) + 1;
			ptr = strchr(file_system_type, ' ');
			if (NULL == ptr) {
				//错误处理
			}
			*ptr = '\0';
			//debug_log(DEBUG_NOISE, "file system type:%s\n", file_system_type);
			break;
		}
	}

	fclose(fp);
	
	//debug_log(DEBUG_NOISE, "Check ReadPen Device:%d\n", errno);

	if (NULL == mount_point) {
		return -Error_Mount_UnMount;
	}

	//多个挂载点的情况
	
	strcpy(point, mount_point);
	strcpy(type, file_system_type);

	return Error_OK;
}

int check_dir(char *dir, char *mount_point, int flag)
{
	int ret = 0;
	char *ptr;
	unsigned int offset = 1;	//不解析 根
	
	char realpathp[256];
	//拼接目录路径
	//strcpy(realpathp, USB_MOUNT_PATH);	//使用动态获取的路径 
	strcpy(realpathp, mount_point);
	strcat(realpathp, "/");
	strcat(realpathp, dir);
	
	do  {
		ptr = strchr(realpathp+offset, '/');
		if (ptr != NULL) {
			*ptr = '\0';
		} 
		
		if (access(realpathp, F_OK) != 0 ) {	//查看目录结构是否存在, 不存在则创建
			errno = 0;
			
			if (flag == 0) {
				ret = -1;
				break;
			} 
			
			ret = mkdir(realpathp, DIR_MODE);
			
			if (ret < 0 ) {
				debug_log(DEBUG_ERROR, "create %s dir failed errno:%d\n", realpathp, errno);
				break;
			}
		} 

		if (ptr) {
			*ptr = '/'; //恢复/
			offset += ptr-realpathp+1;
		} 
	} while (ptr);

	return ret;
}

int startup(void)
{
	bind_sock = socket(AF_INET,SOCK_STREAM,0);
	if (bind_sock < 0) {   
		debug_log(DEBUG_ERROR, "Create Socket Failed. errno :%d\n", errno);
		exit(1);//退出进程
	}   

	int opt = 1;
	setsockopt(bind_sock,SOL_SOCKET,SO_REUSEADDR,&opt,sizeof(opt));

	struct sockaddr_in local;
	local.sin_family = AF_INET;
	local.sin_addr.s_addr = htonl(INADDR_ANY);
	local.sin_port = htons(10008); // 指定固定端口

	int ret = bind(bind_sock,(struct sockaddr *)&local,sizeof(local));
	if ( ret < 0 ) {   
		debug_log(DEBUG_ERROR, "bind fail. errno :%d\n", errno);
		close(bind_sock);
		exit(2);
	}   

	if ( listen(bind_sock, 50) < 0 ) {   
		debug_log(DEBUG_ERROR, "listen fail.\n");
		close(bind_sock);
		exit(3);
	}
	fcntl(bind_sock, F_SETFD, FD_CLOEXEC);
	
	return bind_sock;
}

//{"msg":"OK","status":"true","result":{"a":"0","b":"0","c":"0","d":"0"}}
//{msg:'OK', results:[{type:0,fileName:'文件名称'},{type:0,fileName:'文件名称'}]}

void fname_to_json(cJSON *json, char *directory, char *mount_point)
{
	int ret;
	int len = 0;
	struct stat st;

	struct cJSON_obj_info *cJSON_info, *n;
	
	DIR    *dir;
	struct dirent    *ptr;
	cJSON *Array = cJSON_CreateArray();

	
#define FILEPATH_LENGTH 256
	char realpathp[FILEPATH_LENGTH];
#define TYPE_STR_OBJ "type"
#define FILE_STR_OBJ "fileName"
	
	strcpy(realpathp, mount_point);
	strcat(realpathp, "/");
	strcat(realpathp, directory);
	len = strlen(realpathp);

	dir = opendir(realpathp);
	if (dir) {
		while((ptr = readdir(dir)) != NULL) {
						
			if (ptr->d_name[0] == '.') {
				continue;
			}
			strcat(realpathp, "/");
			strcat(realpathp, ptr->d_name);
			
			ret = lstat(realpathp, &st);
			//debug_log(DEBUG_NOISE, "File:%s lstat:%d\n", realpathp, ret);

			cJSON_info = malloc(sizeof(*cJSON_info));
			memset(cJSON_info, 0, sizeof(*cJSON_info));
			cJSON_info->obj = cJSON_CreateObject();
			
			
			if (S_ISDIR(st.st_mode)) {	//递归
				cJSON_AddNumberToObject(cJSON_info->obj, TYPE_STR_OBJ, 1);
				
			} else { 
				cJSON_AddNumberToObject(cJSON_info->obj, TYPE_STR_OBJ, 0);
			}
			
			cJSON_AddStringToObject(cJSON_info->obj, FILE_STR_OBJ, ptr->d_name);

			list_add(&cJSON_info->next, &cJSON_list);
			
			memset(&realpathp[len], 0, FILEPATH_LENGTH - len);
		}

		list_for_each_entry_safe(cJSON_info, n, &cJSON_list, next) {
			cJSON_AddItemToArray(Array, cJSON_info->obj);
			list_del(&cJSON_info->next);
		}
		
		cJSON_AddItemToObject(json, "result", Array);

		closedir(dir);
	}
	
	//return json_ptr;
}

//create a key-value pair

void url_decode(char *url)
{
	char *ptr;
	char *ptr1;
	char *endptr;
	char buf[2] = {0};
	long int code;

	char *test;
	test = malloc(strlen(url)+1);
	memset(test, 0, strlen(url)+1);
	ptr1 = url;
		
	while ( (ptr = strchr(ptr1, '%')) != NULL) {
		*ptr = '\0';
		//debug_log(DEBUG_NOISE, "\n token :%s \n", ptr1);
		
		strcat(test, ptr1);

		buf[0] = ptr[1];
		buf[1] = ptr[2];
		buf[2] = '\0';

		errno = 0;
		code = strtol(buf, &endptr, 16);
		if ((errno == ERANGE && (code == LONG_MAX || code == LONG_MIN)) || (errno != 0 && code == 0)) {
			debug_log(DEBUG_ERROR, "strtol");
			return;
		}
		
		if (endptr == buf) {
			debug_log(DEBUG_ERROR, "No digits were found\n");
			return;
		}

		if (*endptr != '\0') {       /* Not necessarily an error... */ 
			debug_log(DEBUG_ERROR, "Further characters after number: %s\n", endptr);
			return;
		}
		
		//debug_log(DEBUG_NOISE, "\n code : %c ret:%d %c %c\n", code, code, ptr[1], ptr[2]);

		sprintf(test+strlen(test), "%c", code);
		//debug_log(DEBUG_NOISE, "decode ptr1 ---- %s\n", test);
		
		ptr1 += strlen(ptr1) +3;

	}

	strcat(test, ptr1);

	strcpy(url, test);
	//debug_log(DEBUG_NOISE, "\nafter decode url:%s\n", test);

		
	free(test);
}


#define jquery_tmp_str "jQuery1234567890abcdefgh"

void cJSON_Error(cJSON *json, int err, ...)
{
	int ret;
	va_list args;
	char **url, **dir, **jquery, **http_header, **filename, **change, **offset_str, **length_str;
	
	va_start(args, err);
	
	switch (err) {
		case Error_DownloadIng:
			
			break;
		case Error_Mount:
			ret = va_arg(args, int);
			va_end(args);
			err = -ret;
			break;
		case Error_ProcessBarQuery:
			ret = va_arg(args, int);
			err = -ret;
		case Error_DownloadMethod:
		case Error_ListMethod:
		case Error_RenameMthod:
		case Error_GetDeviceIdMethod:
		case Error_ReadBlockMethod:
		case Error_ProcessBarMethod:
		case Error_WriteBlockMethod:
		case Error_GetVersionMethod:
		case Error_UpdateMethod:
		case Error_Unknown:
			jquery = va_arg(args, char **);
			if (NULL == *jquery) {
				*jquery = jquery_tmp_str;
			}
			
			va_end(args);
			
			break;
		case Error_DeviceNotFound:
			debug_log(DEBUG_ERROR, "Device Not Found.\n");
			break;
		default:
			debug_log(DEBUG_ERROR, "Default Error Code.\n");
			break;
	}

	cJSON_AddNumberToObject(json, cJSONErrorObjStr, err);

	return;
}

void http_get_download_file_length(char *url, long *FileLength)
{
	FILE *pp;
	char command[512];
	
	//获取下载文件长度
	sprintf(command, "wget -s %s 2>&1", url);
	//debug_log(DEBUG_TRACE, "command : %s", command);
	if(!(pp = popen(command, "r"))) {	//会堵塞
		return;
	}

	//debug_log(DEBUG_TRACE, "popen Success.");
	
	while (fgets(command, sizeof(command), pp)) {
		if ( strstr(command, "FileLength:")) {
			//debug_log(DEBUG_INFO, "**************%s********************\n", command);
			sscanf(command, "FileLength: %ld\n", FileLength);
			
			debug_log(DEBUG_INFO, "url:%s FileLength:%d\n", url, *FileLength);
			break;
		} 
	}

	fclose(pp);

	return;
}

void* handler_request(void * arg)
{
	char buf[2048];
	char *response = NULL;
	int i = 0;
	int ret;
	char *url = NULL;
	char *jquery = NULL;
	char *http_header = NULL;
	char *json_ptr = NULL;
	int sock = (int)arg;
	ssize_t s;
	
	cJSON *json = cJSON_CreateObject();
	
	//debug_log(DEBUG_TRACE, "Start Read HTTP Client.\n");
	
	s = read(sock, buf, sizeof(buf)-1);	//读取客户端GET数据 
	if ( s > 0 ) {
		buf[s] = 0;	//尾部补零 字符串形式
		//debug_log(DEBUG_NOISE, "\n before decode \n%s\n", buf);
		url_decode(buf);
		
		//"GET /download?url=http://maiya-1256866573.cos.ap-guangzhou.myqcloud.com/000.dab&dst_dir=/media&flag=end
		if (0 == strncmp(buf, "GET", 3)) { //GET方法： GET

			for (i = 0; i < sizeof(opmethod)/sizeof(opmethod[0])-1; i++) {
				if (0 == strncmp(buf + METHOD_OFFSET, opmethod[i].method_name, strlen(opmethod[i].method_name))) {
					break;
				}
			}
			//if (strcmp(opmethod[i].method_name, "processbar"))
				//debug_log(DEBUG_TRACE, "\n---------Method : %s---------\n", opmethod[i].method_name);
			
			if (g_update_time) {
				gettimeofday(&g_tv, NULL);
				g_time_stop = g_tv.tv_sec*1000 + g_tv.tv_usec/1000;
				g_time1 = g_time_stop - g_time_start;
			}
			
			opmethod[i].func(buf, json, &jquery, &http_header);
					
			json_ptr = cJSON_Print(json);
			
			cJSON_Delete(json);
			
			//debug_log(DEBUG_TRACE, "json string: %s\n len = 0x%lu \n", json_ptr, strlen(json_ptr));

			response = malloc(strlen(ECHO_TOKEN) + strlen(http_header) + strlen(jquery) + strlen("(") + strlen(json_ptr) + strlen(")") + 1);

			//HTTP 响应
			strcpy(response, ECHO_TOKEN);
			strcat(response, jquery);
			strcat(response, "(");
			strcat(response, json_ptr);
			strcat(response, ")");
			
			//debug_log(DEBUG_TRACE, "--->\n%s\n", response);
			write(sock, response, strlen(response));
			
			free(response);
			free(json_ptr);
		}
	}
	
	close(sock);
}

int getnetinfo(char *mac, char *ip, char *bip)
{
	struct ifreq ifreq;
	int sock, i;
	char *ptr;
	struct sockaddr_in sin;
	
	if ((sock = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
		return -1;
	}

	//上报设备的MAC地址
	strcpy(ifreq.ifr_name, "br0");
	
	if(ioctl(sock, SIOCGIFHWADDR, &ifreq) < 0) {	//获取MAC地址
		debug_log(DEBUG_ERROR, "Get MAC fail.\n ");
		close(sock);
		return -1;
	}

	ptr = mac;
	for (i = 0; i < 6; i++) {
		sprintf(ptr, "%02x", (unsigned char)ifreq.ifr_hwaddr.sa_data[i]);
		if (i != 5) {
			ptr += strlen(ptr);
			sprintf(ptr, ":");
			ptr += strlen(ptr);
		}
	}
	
	strcpy(ifreq.ifr_name, APCLI_INTERFACE);
	if (ioctl(sock, SIOCGIFADDR, &ifreq) < 0) {
		debug_log(DEBUG_ERROR, "ioctl error: %s\n", strerror(errno));
		close(sock);
		return -1;
	}
	memcpy(&sin, &ifreq.ifr_addr, sizeof(sin));
	snprintf(ip, 17, "%s", inet_ntoa(sin.sin_addr));
	
	if (ioctl(sock, SIOCGIFBRDADDR, &ifreq) < 0) {
		debug_log(DEBUG_ERROR, "ioctl error: %s\n", strerror(errno));
		close(sock);
		return -1;
	}
	memcpy(&sin, &ifreq.ifr_addr, sizeof(sin));
	snprintf(bip, 17, "%s", inet_ntoa(sin.sin_addr));
 
	
	close(sock);
	
	return 0;
}

static void signal_handle(void)
{
	signal(SIGCLD, SIG_IGN);
}


struct maiya_dev_status {
	char dev_mac[MAC_ADDR_LENGTH];
	char conn_stat[11];
	char conn_ip[IP_ADDR_LENGTH];
	char conn_ssid[32];
	char verion[30];
};
pthread_t g_check_network_tid;


void *dev_found_thread(void * arg)
{
	char *p;
	int sock;
	int flags;
	int ret, i;
	int maxfd = 0;
	int recvLen;
	char *send_data;
	fd_set select_fds;
	struct timeval timeout;
	unsigned int addrLen;
	char recvBuffer[128];
	struct sockaddr_in toAddr, fromAddr;
	char bip[IP_ADDR_LENGTH];
	
	sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
	if (sock < 0) {
		debug_log(DEBUG_ERROR, "socket Failed.\n");
		pthread_exit(0);
	}

	int yes = 1;
	setsockopt(sock, SOL_SOCKET, SO_BROADCAST, &yes, sizeof(yes));

	int on = 1;
	setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on));

	memset(&fromAddr, 0, sizeof(fromAddr));
	fromAddr.sin_family = AF_INET;
	fromAddr.sin_addr.s_addr = htonl(INADDR_ANY);
	fromAddr.sin_port = htons(9988);
	
	if (bind(sock, (struct sockaddr*)&fromAddr, sizeof(fromAddr)) < 0) {
		debug_log(DEBUG_ERROR, "ERROR bind");
		close(sock);
		pthread_exit((void *)1);
	}

	flags = fcntl(sock,F_GETFL,0);
	fcntl(sock, F_SETFL, flags | O_NONBLOCK);

	while (1) {
		FD_ZERO(&select_fds);
		
		FD_SET(sock, &select_fds); 
		maxfd = sock;
		
		if (g_update_ok)
			break;
		timeout.tv_sec = 3;
		timeout.tv_usec = 0;

		ret = select(maxfd+1, &select_fds, NULL, NULL, &timeout);
		
		if (0 == ret)
			continue;
		
		if ( (g_check_network_tid != 0) && !pthread_is_alive(g_check_network_tid)) {
			//濡傛灉绾跨▼娑堝け
			g_check_network_tid = 0;
		}
		
		if (ret > 0) {
			if (FD_ISSET(sock, &select_fds)) {
				addrLen = sizeof(toAddr);
				if ((recvLen = recvfrom(sock, recvBuffer, 127, 0, (struct sockaddr*)&toAddr, &addrLen)) < 0) {
					debug_log(DEBUG_ERROR, "ERROR: recvfrom return:%d", recvLen);
					break;
				}

				recvBuffer[recvLen] = '\0';

				if (strstr(recvBuffer, "HLKTECH:") == NULL) {
					debug_log(DEBUG_DEBUG, "recv Other String :%s\n", recvBuffer);
					continue;
				} 
				
				if (0 == g_check_network_tid) {
					char *host = NULL;
					char *ip;
					char *ptr;
					
					//syslog(LOG_DEBUG, " Recv Server :%s\n", recvBuffer);
					
					//parse Ip
					ip = strchr(recvBuffer, ':');
					ip++;
					ptr = strrchr(ip, '\r');
					if (ptr != NULL) {
						*ptr = '\0';
					} else {
						syslog(LOG_DEBUG, " No \\r\\n \n");
						continue;
					}
					
					syslog(LOG_DEBUG, " Recv Server :%s Ip:%s\n", recvBuffer, ip);
					
					if (!is_ip(ip)) {
						//瑙ｆ瀽host
						host = host_parse(ip);
						if (NULL == host)
							continue;
					}
					if (factory_server != NULL) free(factory_server);

					if (host) {
						factory_server = strdup(host);
						g_network_probe_data.type = 2;	//1 鏄偣鍒嗗崄杩涘埗IP		2. 浣跨敤host
					} else {
						factory_server = strdup(ip);
						g_network_probe_data.type = 1;	//1 鏄偣鍒嗗崄杩涘埗IP		2. 浣跨敤host
					}

					syslog(LOG_DEBUG, "Start Connect Server :%s", factory_server);

					//鍚姩 ping绾跨▼
					
					strcpy(g_network_probe_data.addr, factory_server);
					g_network_probe_data.timeout.tv_sec = 10;
					g_network_probe_data.timeout.tv_usec = 0;
					g_network_probe_data.ping_internal = 1000*1000;
					ping_thread_run = 1;
					pthread_create(&g_check_network_tid, NULL, network_probe_thread, (void *)&g_network_probe_data);
					(void)pthread_detach(g_check_network_tid);
				}
				//break;
			}
		} 
	}
	
	if (sock)
		close(sock);
	
	pthread_detach(pthread_self());
	
	return ((void*)0);
}

void *wifi_set_thread(void *args)
{
	const char *fifo_name = WIFI_AUTO_FIFO;
	int pipe_fd = -1;
	int res = 0;
	const int open_mode = O_RDONLY|O_NONBLOCK;
	int bytes_sent = 0;
	struct wifi_message _msg;
	struct wifi_message *msg = &_msg;

again:
	do_system("rm -f %s", WIFI_AUTO_FIFO);
	
	res = mkfifo(fifo_name, 0777);
	if (res != 0) {
		debug_log(DEBUG_DEBUG, "MKFIFO Failed.\n");
		goto again;
	}
	
	//以只写阻塞方式打开FIFO文件，以只读方式打开数据文件
	pipe_fd = open(fifo_name, open_mode);
	if (pipe_fd < 0) {
		goto again;
	}
	
	do {
		debug_log(DEBUG_DEBUG, "Wait FiFo Data.\n");
		do {
			res = read(pipe_fd, msg, sizeof(struct wifi_message));
			sleep(1);
		} while ( res <= 0);
		
		if (res != sizeof(struct wifi_message)) {
			debug_log(DEBUG_ERROR, "read Data size :%d errno:%d %s\n", res, errno, strerror(errno));
		} else {
			debug_log(DEBUG_DEBUG, "WX Config ssid:%s passwd:%s AutoMode:%s EncType:%s Ch:%s\n", 
							msg->ssid, msg->passwd, msg->AutoMode, msg->EncType, msg->Channel);
			
			//led_ctrl_send_msg(NET_DISCONNECT, LED_PRI_HTTPSERVER, LED_PRI_HTTPSERVER);
			res = wifi_ap_connect(msg->ssid, msg->passwd, msg->AutoMode, msg->EncType, msg->Channel, WIFI_NOT_STORE);

			if (0 == res) {
				#if 0
				int nvram_id;
				
				nvram_id = getNvramIndex("2860");
			
				nvram_init(nvram_id);
				
				nvram_bufset(nvram_id, "AutoChannelSelect", "0");
				nvram_bufset(nvram_id, "Channel", msg->Channel);
				
				
				nvram_bufset(nvram_id, "ApCliAuthMode", msg->AutoMode);
				nvram_bufset(nvram_id, "ApCliEncrypType", msg->EncType);
				
				
				nvram_bufset(nvram_id, "ApCliDefaultKeyID", "1");
				nvram_bufset(nvram_id, "ApCliKey1Type", "1");
				
				nvram_bufset(nvram_id, "ApCliKey2Type", "1");
				nvram_bufset(nvram_id, "ApCliKey3Type", "1");
				nvram_bufset(nvram_id, "ApCliKey4Type", "1");
				nvram_bufset(nvram_id, "ApCliKey1Str", "1");
				nvram_bufset(nvram_id, "ApCliKey2Str", "1");
				nvram_bufset(nvram_id, "ApCliKey3Str", "1");
				nvram_bufset(nvram_id, "ApCliKey4Str", "1");	
					
				nvram_bufset(nvram_id, "ApCliSsid", msg->ssid);
				nvram_bufset(nvram_id, "ApCliWPAPSK", msg->passwd);
				nvram_bufset(nvram_id, "ApCliEnable", "1");
					
				nvram_commit(nvram_id);
				
				nvram_close(nvram_id);
				#endif
			}
			
		}
		
	} while(1);

	pthread_detach(pthread_self());
	
	return ((void*)0);
}


void print_version_to_console(void)
{
	FILE *fp;
	char *ptr;
	char buf[256];
	char *end = NULL;
	char version[64] = {0};
	
	fp = fopen("/proc/version", "r");

	ptr = fgets(buf, 256, fp);

	ptr = strstr(buf, FIRMWARE_START);
	if (ptr != NULL) {
		strcpy(version, ptr);
		version[strlen(version)-1] = '\0';
	}

	fclose(fp);

	fp = fopen("/dev/console", "a+");
	fprintf(fp, "%s", version);
	fclose(fp);

	debug_log(DEBUG_DEBUG, "HLK Factory Version:%s", version);

	return;
}

#if 0
void ap_connect_check(void)
{
	char *p;
	int nvram_id;
	int ret;
	char *ch = NULL;
	int store_ch = 0;
	char *ssid = NULL;
	char Channel[4+1] = {0};
	char AutoMode[20] = {0}, EncType[20]= {0};
	
	/*妫?鏌ユ槸鍚﹁繛鎺ヤ笂AP*/

	nvram_id = getNvramIndex("2860");
	
	nvram_init(nvram_id);

	p = (char *)nvram_get(nvram_id, (char *)"ApCliSsid");
	if ( (p != NULL) && (*p != '\0') ) {
		debug_log(DEBUG_DEBUG, "Config SSID:%d", *p);
		ssid = strdup(p);
	} else {
		goto end;
	}

	if (iwpriv_get_apcli_status(ssid) < 0) {	//鏈繛鎺P
		//鎵弿鍛ㄥ洿鐑偣锛? 
		debug_log(DEBUG_DEBUG, "Not Connect Ap. Config SSID:%s", ssid);
		ret = iwpriv_get_sitesurvey(ssid, AutoMode, EncType, Channel, NULL);
		if (ret < 0) {
			goto end;
		}
		//鎵惧埌ap 鍒ゆ柇淇￠亾鏄惁鏀瑰彉
		debug_log(DEBUG_DEBUG, "Scanned to AP And Channel:%d AutoMod:%s EncType:%s ", atoi(Channel), AutoMode, EncType);
		p = nvram_get(nvram_id, "Channel");
		if (p != NULL) {
			ch = strdup(p);

			if ( atoi(ch) != atoi(Channel) ) {
				debug_log(DEBUG_DEBUG, "Store Channel :%d", atoi(ch) );
				store_ch = 1;
			}
		} else {
			store_ch = 1;
		}
		
		if (store_ch) {
			nvram_bufset(nvram_id, "Channel", Channel);
		}
		
		do_system("iwpriv apcli0 set Channel=%s", Channel);	//鍒囨崲鍒板綋鍓岮P鎵?鍦ㄥ緱淇￠亾涓?
	}

end:
	if (ssid) free(ssid);
	if (ch) free(ch);
	nvram_close(nvram_id);

	return;
}
#endif

struct network_probe_data g_network_probe_data;
void network_status_proc(int status)
{
	int i = 0;
	int ret;
	int mqtt1_status = -1, mqtt2_status = -1;
	int mqtt_status = -1;
	
	if (1 == status) {
		led_ctrl_send_msg(NET_DISCONNECT, LED_PRI_HTTPSERVER, LED_PRI_HTTPSERVER);
		//ap_connect_check();
	} else {
		led_ctrl_send_msg(NET_CONNECTED, LED_PRI_HTTPSERVER, LED_PRI_HTTPSERVER);
		factory_proc();
	}
	//test
}

unsigned int pthread_is_alive(pthread_t tid)
{  
    int pthread_kill_err;
	
    pthread_kill_err = pthread_kill(tid, 0);
  
	if (pthread_kill_err == ESRCH)
		return 0;
	else if (pthread_kill_err == EINVAL)  
		return 1;
	else  
		return 1;
}

#define PID_FILE "/var/run/hilink_server.pid"

#define HTTP_UPDATE_DEV_INFO_TIMEOUT 12
int main(int argc, char **argv)
{	
	struct timeval tv;
	pthread_t led_tid;
	pthread_t dev_fount_tid;
	pthread_t wifi_set_tid;
	pthread_t serial_tid;
	struct timeval select_timeout;
	struct timeval timeout;
	struct timeval update_devinfo_timeout = {60, 0};
	struct timeval net_status_update = {5, 0};
	struct timeval download_query_timeout = {5, 0};
	struct timeval cur = {0}, update_devinfo_last = {0}, net_status_last = {0}, download_status_last = {0};
	struct timeval dquery = {0};
	int listen_sock, ping_sock = 0;
	int max_sock;
	int ping_cnt = 0;
	
	//hlk_close_alive_timer();
	flash_init_info();
	hlk_get_chip_id();

		
	pthread_create(&led_tid, NULL, led_control_task, NULL);
	sleep(1);

	if ( 2 == argc) {
		if (strchr(argv[1], 'g')) {
			debug_level = DEBUG_NOISE;
			debug_log(DEBUG_DEBUG, "HTTP SERVER has Param:%s\n", argv[1]);
		} 
	}
	//do_system("kill -9 `pidof wget` > /dev/null 2>&1");
	
	process_run_lock(PID_FILE);
	signal_handle();
	
	//print_version_to_console();
	//serial_commit_to_server();
	
	listen_sock = startup();

	INIT_LIST_HEAD(&cJSON_list);
	INIT_LIST_HEAD(&cJSON_wifiscan_list);

	download_init();
	update_init();

	system("echo 16384 > /proc/sys/net/netfilter/nf_conntrack_max");	//扩充conntrack数量， 尽量避免kernel nf_conntrack: table full, dropping packet
	system("echo 1 > /proc/sys/net/ipv4/tcp_tw_reuse");	//开启TCP连接中TIME-WAIT sockets的快速回收，默认为0，表示关闭
	system("echo 1 > /proc/sys/net/ipv4/tcp_tw_recycle");	//开启重用。允许将TIME-WAIT sockets重新用于新的TCP连接，默认为0，表示关闭
	system("echo 5 > /proc/sys/net/ipv4/tcp_fin_timeout");	//减少fin timeout得时间
	system("echo 1024 > /proc/sys/net/ipv4/tcp_max_syn_backlog");	//表示SYN队列的长度，默认为128，加大队列长度为8192，可以容纳更多等待连接的网络连接数
	system("echo 8192 > /proc/sys/net/ipv4/tcp_max_tw_buckets");	//系统同时保持TIME_WAIT套接字的最大数量，如果超过这个数字，TIME_WAIT套接字将立刻被清除并打印警告信息

	led_ctrl_send_msg(NET_DISCONNECT, LED_PRI_HTTPSERVER, LED_PRI_HTTPSERVER);
	//led_ctrl_send_msg(NET_NO_COMMUNICAT, LED_PRI_PROCESS, LED_PRI_HTTPSERVER);
	//led_ctrl_send_msg(NET_DEBUG_BLINK_ON, LED_PRI_HTTPSERVER, LED_PRI_HTTPSERVER);
	
	//pthread_create(&serial_tid, NULL, serial_commit_to_server, NULL);
	
	//(void)pthread_detach(serial_tid);
	
	ping_res_target = network_status_proc;
		
	pthread_create(&dev_fount_tid, NULL, dev_found_thread, NULL);
	pthread_create(&wifi_set_tid, NULL, wifi_set_thread, NULL);	
	
	(void)pthread_detach(led_tid);
	(void)pthread_detach(dev_fount_tid);
	(void)pthread_detach(wifi_set_tid);
	
	gettimeofday(&dquery, NULL);
	http_run = 1;

	while (http_run) {
		int err = 0;
		struct sockaddr_in client;
		fd_set read_set;
		socklen_t len = sizeof(client);
	
		FD_ZERO(&read_set);
		FD_SET(listen_sock, &read_set);
		max_sock = listen_sock;
		
		select_timeout.tv_sec = 5;
		select_timeout.tv_usec = 0;

		err = select(max_sock+1, &read_set, NULL, NULL, &select_timeout) ;
		if (err < 0) {
			if (errno != EINTR) {
				debug_log(DEBUG_ERROR, "select failed. err=%d and return\n", errno);
				continue;
			}
			
			errno = 0;
			continue;
		}
		
		if (err == 0) {	//timeout

			continue;
		}

		if (FD_ISSET(listen_sock, &read_set)) {
			int sock = accept(listen_sock, (struct sockaddr*)&client, &len);
			if (sock < 0) {
				debug_log(DEBUG_ERROR, "accept fail %s.\n", strerror(errno));
				continue;
			}
			
			int opt = 1;setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

			int flag = fcntl(sock, F_GETFD, 0);
			fcntl(sock, F_SETFD, flag|FD_CLOEXEC);
			
			led_ctrl_send_msg(NET_COMMUNICATING, LED_PRI_PROCESS, LED_PRI_PROCESS);
		
			(void)handler_request((void *)sock);
			
			if (pthread_mutex_trylock(&update_lock)) {
				continue;
			} else {
				pthread_mutex_unlock(&update_lock);
			}
			
			if (!is_downloading()) {
				led_ctrl_send_msg(NET_NO_COMMUNICAT, LED_PRI_PROCESS, LED_PRI_HTTPSERVER);
			}
		}
	}

	sleep(1);
	
	do_system("reboot");
	
	return 0; 
}
