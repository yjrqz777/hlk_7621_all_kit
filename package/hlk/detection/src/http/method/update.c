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
#include <sys/mman.h>


#include "cJSON.h"
#include "led.h"

#include "common.h"
#include "http_server.h"
#include "des.h"

#define KEY "H@L9K*(688jkdf98325&%*((&532234566xdetr09sdfkw3njxci83027%^&^^%7"

#define get_key(x) (KEY)

#define FIRMWARE_PATH "/tmp/hlk_firmware"
#define FACTORY_PATH "/tmp/factory.bin"
#define FIRMWARE_UPDATE_TIME	50	//这个时间由实际测试得出 不一定很准确

#define FIRMWARE_VERSION_OFFSET 	0
#define FIRMWARE_MD5_OFFSET 		64
#define FIRMWARE_OFFSET 			128

#define FIRMWARE_KERNEL_OFFSET 0x50000


enum firmware_type {
	HLK_FIRMWARE_TRANS_7688A = 0,	//0
	HLK_FIRMWARE_TRANS_7688AS,
	HLK_FIRMWARE_TRANS_7628N,
	HLK_FIRMWARE_TRANS_7628NS,
	HLK_FIRMWARE_TRANS_7628D,
	HLK_FIRMWARE_TRANS_RM04N,	//5
	HLK_FIRMWARE_TRANS_RM28E,
	HLK_FIRMWARE_TRANS_GD01,
	HLK_FIRMWARE_TRANS_7621,
	HLK_FIRMWARE_OPENWRT_7688A,
	HLK_FIRMWARE_OPENWRT_7688AS,
	HLK_FIRMWARE_OPENWRT_7628N,	//10
	HLK_FIRMWARE_OPENWRT_7628NS,
	HLK_FIRMWARE_OPENWRT_7628D,
	HLK_FIRMWARE_OPENWRT_RM28E,
	HLK_FIRMWARE_OPENWRT_GD01,
	HLK_FIRMWARE_OPENWRT_7621,
	HLK_FIRMWARE_UBOOT_7688A,	//15
	HLK_FIRMWARE_UBOOT_7688AS,
	HLK_FIRMWARE_UBOOT_7628N,
	HLK_FIRMWARE_UBOOT_7628NS,
	HLK_FIRMWARE_UBOOT_7628D,
	HLK_FIRMWARE_UBOOT_RM04N,	//20
	HLK_FIRMWARE_UBOOT_RM28E,
	HLK_FIRMWARE_UBOOT_GD01,
	HLK_FIRMWARE_UBOOT_7621,
	
	HLK_FIRMWARE_IMAGE_8M,
	HLK_FIRMWARE_IMAGE_16M,	//25
	HLK_FIRMWARE_IMAGE_32M,

	HLK_FIRMWARE_UBOOT_ENV,

	HLK_FIRMWARE_CUSTOM,
	
	HLK_FIRMWARE_UNKNOWN,
};


#define IH_MAGIC    0x27051956
#define IH_NMLEN    32
typedef struct image_header {
	uint32_t    ih_magic;   /* Image Header Magic Number    */
	uint32_t    ih_hcrc;    /* Image Header CRC Checksum    */
	uint32_t    ih_time;    /* Image Creation Timestamp */
	uint32_t    ih_size;    /* Image Data Size      */
	uint32_t    ih_load;    /* Data  Load  Address      */
	uint32_t    ih_ep;      /* Entry Point Address      */
	uint32_t    ih_dcrc;    /* Image Data CRC Checksum  */
	uint8_t     ih_os;      /* Operating System     */
	uint8_t     ih_arch;    /* CPU architecture     */
	uint8_t     ih_type;    /* Image Type           */
	uint8_t     ih_comp;    /* Compression Type     */
	uint8_t     ih_name[IH_NMLEN];  /* Image Name       */
} image_header_t;

struct update_info {
	unsigned int Firmware_Length;
	unsigned int current_length;	//下载进度
	time_t startTime;	//下载启动时间
	time_t updateTime;	//固件升级时间
	int timeout; 	//超时时间
	pid_t download_pid;	//下载进程
	pid_t update_pid;	//升级进程
	
	unsigned long download_ratio;	//下载进度
	unsigned long update_ratio;		//升级进度

	char update_version[64];	//更新版本号
	char url[1024];
	char filename[128];
	char file_md5[64];
	char firmware_type[32];

	int error_code;
	enum firmware_type firmwaretype;
	pthread_t update_tid;
};

struct update_info *g_update_info = NULL;
pthread_mutex_t update_lock;
pthread_cond_t update_cond;

inline unsigned int getMTDPartSize(char *part)
{
	char buf[128], name[32], size[32], dev[32], erase[32];
	unsigned int result=0;
	
	FILE *fp = fopen("/proc/mtd", "r");
	if (!fp) {
		fprintf(stderr, "mtd support not enable?");
		return -1;
	}
	
	while (fgets(buf, sizeof(buf), fp)) {
		sscanf(buf, "%s %s %s %s", dev, size, erase, name);
		if (!strcmp(name, part)) {
			result = strtol(size, NULL, 16);
			break;
		}
	}
	fclose(fp);
	
	return result;
}


int firmware_check(void)
{
	struct stat sbuf;

	int  data_len;
	char *data;
	unsigned char *ptr;
	unsigned long checksum;

	image_header_t header;
	image_header_t *hdr = &header;
	int ifd;

	if ((unsigned int)g_update_info->Firmware_Length < sizeof(image_header_t)) {
		debug_log(DEBUG_TRACE, "Bad size: \"%s\" is no valid image\n", FIRMWARE_PATH);
		return -1;
	}

	ifd = open(FIRMWARE_PATH, O_RDONLY);
	if (!ifd) {
		debug_log(DEBUG_TRACE, "Can't open %s: %s\n", FIRMWARE_PATH, strerror(errno));
		return -1;
	}

	if (fstat(ifd, &sbuf) < 0) {
		close(ifd);
		debug_log(DEBUG_TRACE, "Can't stat %s: %s\n", FIRMWARE_PATH, strerror(errno));
		return -1;
	}

	ptr = (unsigned char *)mmap(0, sbuf.st_size, PROT_READ, MAP_SHARED, ifd, 0);
	if ((caddr_t)ptr == (caddr_t)-1) {
		close(ifd);
		debug_log(DEBUG_TRACE, "Can't mmap %s: %s\n", FIRMWARE_PATH, strerror(errno));
		return -1;
	}
	
	/*
	 *  handle Header CRC32
	 */
	memcpy (hdr, ptr, sizeof(image_header_t));

	if (ntohl(hdr->ih_magic) != IH_MAGIC) {
		munmap(ptr, g_update_info->Firmware_Length);
		close(ifd);
		debug_log(DEBUG_TRACE, "Bad Magic Number: \"%s\" is no valid image\n", FIRMWARE_PATH);
		return -1;
	}

	data = (char *)hdr;

	checksum = ntohl(hdr->ih_hcrc);
	hdr->ih_hcrc = htonl(0);	/* clear for re-calculation */

	if (crc32 (0, data, sizeof(image_header_t)) != checksum) {
		munmap(ptr, g_update_info->Firmware_Length);
		close(ifd);
		debug_log(DEBUG_TRACE, "*** Warning: \"%s\" has bad header checksum!\n", FIRMWARE_PATH);
		return -1;
	}

	/*
	 *  handle Data CRC32
	 */
	data = (char *)(ptr + sizeof(image_header_t));
	data_len  = g_update_info->Firmware_Length - sizeof(image_header_t) ;

	if (crc32 (0, data, data_len) != ntohl(hdr->ih_dcrc)) {
		munmap(ptr, g_update_info->Firmware_Length);
		close(ifd);
		debug_log (DEBUG_TRACE, "*** Warning: \"%s\" has corrupted data!\n", FIRMWARE_PATH);
		return -1;
	}

	/*
	 * compare MTD partition size and image size
	 */
	if(g_update_info->Firmware_Length > getMTDPartSize("\"Kernel\"")){
		munmap(ptr, g_update_info->Firmware_Length);
		close(ifd);
		debug_log(DEBUG_TRACE, "*** Warning: the image file(0x%x) is bigger than Kernel MTD partition.\n", g_update_info->Firmware_Length);
		return -1;
	}

	munmap(ptr, g_update_info->Firmware_Length);
	close(ifd);

	return 0;
}

void Decrypt(unsigned char *data, unsigned int len)
{
	unsigned int i;
	unsigned char *p;
	
	p = data + 3;
	for (i = 0; i < ((len-3)/8); i++) {
		Lib_DES(p, get_key(i), 0);
		p += 8;
	}
	
	p = data;
	for(i = 0; i < (len/8); i++) {
		Lib_DES(p, get_key(i), 0);
		p+=8;
	}
}

int hilink_read(int fd, char *buf, unsigned long readlen)
{
	int ret;
	int offset = 0;
	
	do {
		ret = read(fd, buf+offset, readlen);
		if (ret < 0) {
			if (errno == EINTR) {
				debug_log(DEBUG_DEBUG, "read EINTR");
				continue;
			}
			return -1;
		}
		//debug_log(DEBUG_DEBUG, "read OFFSET :%d readlen:%d\n", offset, readlen);
		offset += ret;
	} while (offset < readlen);

	return 0;
}

int hilink_write(int fd, char *buf, unsigned long writelen)
{
	int ret;
	int offset= 0;
	
	do {
		ret = write(fd, buf+offset, writelen-offset);
		if (ret < 0) {
			if (errno == EINTR) {
				continue;
			}
			return -1;
		}
		offset += ret;
	} while (offset < writelen);

	return 0;
}

int firmware_get_version(char *version)
{
	int fd;
	char buf[64];
	int ret = -1;
	
	fd = open(FIRMWARE_PATH, O_RDWR);
	if (fd > 0 ) {
		if (0 ==  (ret = hilink_read(fd, buf, 64))) {
			strcpy(version, buf);
		}
		
		close(fd);
	}

	return ret;
}

int firmware_calc_md5(char *md5, char *filename)
{
	FILE *pp;
	char command[512];
	
	//获取下载文件长度
	sprintf(command, "md5sum %s |awk '{print $1}'", filename);
	if(!(pp = popen(command, "r"))) {
		return -1;
	}
	
	while (fgets(command, sizeof(command), pp)) {
		strcpy(md5, command);
		break;
	}

	fclose(pp);

	return 0;
}

int firmware_get_md5(char *md5)
{
	int fd;
	char buf[64];
	int ret = -1;
	
	fd = open(FIRMWARE_PATH, O_RDWR);
	if (fd > 0 ) {
		lseek(fd, FIRMWARE_MD5_OFFSET, SEEK_SET);
		if (0 ==  (ret = hilink_read(fd, buf, 64))) {
			strcpy(md5, buf);
		}
		
		close(fd);
	}

	return ret;
}


int firmware_md5_check(char *file_md5, char *calc_md5)
{
	int ret = -1;
	//	
	
	return -1;
}

#define MD5_FILE "/tmp/md5_file"
int flash_md5_check(char *file_md5)
{
	int ret = 0;
	char md5[64] = {0};
	struct stat stat;
	char cmd_buf[256] = {0};
	
	
	//计算flash中的md5 然后 和 烧录镜像比对 镜像必须是64k对齐的
	switch (g_update_info->firmwaretype) {
		case HLK_FIRMWARE_TRANS_7688A:
		case HLK_FIRMWARE_TRANS_GD01:
		case HLK_FIRMWARE_TRANS_7628N:
		case HLK_FIRMWARE_TRANS_7688AS:
		case HLK_FIRMWARE_TRANS_7628NS:
		case HLK_FIRMWARE_TRANS_7628D:
		case HLK_FIRMWARE_TRANS_RM04N:
		case HLK_FIRMWARE_TRANS_RM28E:
		case HLK_FIRMWARE_OPENWRT_7688A:
		case HLK_FIRMWARE_OPENWRT_7688AS:
		case HLK_FIRMWARE_OPENWRT_7628N:
		case HLK_FIRMWARE_OPENWRT_7628NS:
		case HLK_FIRMWARE_OPENWRT_7628D:
		case HLK_FIRMWARE_OPENWRT_RM28E:
		case HLK_FIRMWARE_OPENWRT_GD01:
		case HLK_FIRMWARE_OPENWRT_7621:
			sprintf(cmd_buf, "dd if=/dev/mtd0 of=%s bs=64k count=%d skip=%d", MD5_FILE, (g_update_info->Firmware_Length/(64*1024) ),  5);
			system(cmd_buf);
			break;
			
		case HLK_FIRMWARE_UBOOT_7688A:
		case HLK_FIRMWARE_UBOOT_7688AS:
		case HLK_FIRMWARE_UBOOT_7628N:
		case HLK_FIRMWARE_UBOOT_7628NS:
		case HLK_FIRMWARE_UBOOT_7628D:
		case HLK_FIRMWARE_UBOOT_RM04N:
		case HLK_FIRMWARE_UBOOT_RM28E:
		case HLK_FIRMWARE_UBOOT_GD01:
		case HLK_FIRMWARE_UBOOT_7621:
			sprintf(cmd_buf, "dd if=/dev/mtd1 of=%s bs=64k count=%d", MD5_FILE, (g_update_info->Firmware_Length/(64*1024) ) );
			syslog(LOG_DEBUG, "Flash Read Md5 File :%lx dd command:%s", g_update_info->Firmware_Length, cmd_buf);
			system(cmd_buf);
			break;
			
		case HLK_FIRMWARE_IMAGE_8M:
		case HLK_FIRMWARE_IMAGE_16M:
		case HLK_FIRMWARE_IMAGE_32M:
			sprintf(cmd_buf, "dd if=/dev/mtd0 of=%s bs=64k count=%d", MD5_FILE, (g_update_info->Firmware_Length/(64*1024) ) );
			syslog(LOG_DEBUG, "Flash Read Md5 File :%lx dd command:%s", g_update_info->Firmware_Length, cmd_buf);
			system(cmd_buf);
			break;
		default:
			break;
	}
	
	if (access(MD5_FILE, R_OK) != 0) {
		ret = -1;
		goto end;
	}
	
	lstat(MD5_FILE, &stat);
	syslog(LOG_DEBUG ,"MD5 File Size:%lx origin file size:%lx ", stat.st_size, g_update_info->Firmware_Length);
	
	if (stat.st_size != g_update_info->Firmware_Length) {
		ret = -1;
		goto end;
	}

	do {
		firmware_calc_md5(md5, MD5_FILE);
		//syslog(LOG_DEBUG, "Md5 Size:%d - %s EndStr:%x", strlen(md5), md5, (unsigned char)md5[strlen(md5)-1]);
		
		if (strlen(md5) == 33) {
			break;
		}
		md5[0] = '\0';
	} while (1);	//防止获取MD5失败， 不可能获取不到MD5得

	syslog(LOG_DEBUG, "Flash Md5:%s Origin Md5:%s", md5, g_update_info->file_md5);

	memset(cmd_buf, 0, 256);
	sprintf(cmd_buf, "rm -f %s", MD5_FILE);

	
	if (0 == strcmp(g_update_info->firmware_type, "image") ) {
		//计算出MD5后 恢复出厂分区
		if (access(FACTORY_PATH, R_OK) != 0) {
			ret = -2;
			goto end;
		}
		sprintf(cmd_buf, "mtd_write write %s Factory", FACTORY_PATH);
		system(cmd_buf);
	}
	
	if (strcmp(md5, g_update_info->file_md5)) {
		ret = -1;
		goto end;
	}
	
end:
	if (-1 == ret)
		g_update_info->error_code = Error_UpdateFirmwareMd5NotMatch;
	else if (-2 == ret) 
		g_update_info->error_code = Error_UpdateNotRestoreFactory;
		
	return ret;
}

/*固件分为三个部分
	64字节 是固件的版本号
	64字节 固件解密后的md5
	128字节后的 加密后的固件
*/
int firmware_decrypt(void)
{
	int fd;
	char *buf = NULL;
	int ret = -1;

	buf = malloc(g_update_info->Firmware_Length);
	if (NULL == buf) {
		return -1;
	}
	
	fd = open(FIRMWARE_PATH, O_RDWR);
	if (fd > 0 ) {
		lseek(fd, FIRMWARE_OFFSET, SEEK_SET);
		if (0 ==  (ret = hilink_read(fd, buf, g_update_info->Firmware_Length-FIRMWARE_OFFSET))) {
			close(fd);
			Decrypt(buf, g_update_info->Firmware_Length-FIRMWARE_OFFSET);
			fd = open(FIRMWARE_PATH, O_WRONLY | O_TRUNC);
			ret = hilink_write(fd, buf, g_update_info->Firmware_Length-FIRMWARE_OFFSET);
			g_update_info->Firmware_Length -= FIRMWARE_OFFSET;
		}
		
		close(fd);
	}

	return ret;
}

/*固件分为三个部分
	64字节 是固件的版本号
	64字节 固件解密后的md5
	128字节后的 是未加密得固件
*/
int firmware_independent(void)
{
	int fd;
	char *buf = NULL;
	int ret = -1;

	buf = malloc(g_update_info->Firmware_Length);
	if (NULL == buf) {
		return -1;
	}
	
	fd = open(FIRMWARE_PATH, O_RDWR);
	if (fd > 0 ) {
		lseek(fd, FIRMWARE_OFFSET, SEEK_SET);
		if (0 ==  (ret = hilink_read(fd, buf, g_update_info->Firmware_Length-FIRMWARE_OFFSET))) {
			close(fd);
			fd = open(FIRMWARE_PATH, O_WRONLY | O_TRUNC);
			ret = hilink_write(fd, buf, g_update_info->Firmware_Length-FIRMWARE_OFFSET);
			g_update_info->Firmware_Length -= FIRMWARE_OFFSET;
		}
		
		close(fd);
	}

	return ret;
}


int firmware_update_query(unsigned long *processbar)
{
	if (NULL == g_update_info) {
		return Error_UpdateQueryFail;
	}

	//查询固件是否下载完成
	*processbar =( (g_update_info->download_ratio>>1) + g_update_info->update_ratio);
	//debug_log(DEBUG_TRACE, "Download Ratio:%d Update Ratio:%d processbar:%d", g_update_info->download_ratio, g_update_info->update_ratio, *processbar);

	return g_update_info->error_code;
}

int firmware_download(char *url)
{	
	long FileLength = 0;
	int pid;

	http_get_download_file_length(url, &FileLength);

	if (0 == FileLength) {
		debug_log(DEBUG_TRACE, "Get FileLength Fail %s", url);
		return -1;
	}

	pid = fork();
	if (-1 == pid) {
		return -1;
	} else if (pid == 0) {  
		debug_log(DEBUG_TRACE, "Start Download Firmware");
		char * argv[] = {"wget", url, "-P", "/tmp/", "-O", FIRMWARE_PATH, NULL};
		if (execvp("/usr/bin/wget", argv) != 0) {
			debug_log(DEBUG_ERROR, "execlp failed %n\n", errno);
		}
	}

	g_update_info = malloc(sizeof(struct update_info));
	memset(g_update_info, 0, sizeof(struct update_info));

	g_update_info->Firmware_Length = FileLength;
	g_update_info->download_pid = pid;
	g_update_info->startTime = time(NULL);
	g_update_info->timeout = g_update_info->startTime+7200;
	
	return 0;
}

//http://192.168.16.254:10008/softwareUpdate?url=http://120.78.187.40:8090/upload/maiya.img1553045943&flag=end&callback=_jsonpsfq2yme1gul
int update_url_parse(char *getbuf, char **url, char **jquery, char **http_header, char **filename)
{
	char *ptr;

	if (ptr = strstr(getbuf, HTTP_HEADER_TOKEN)) {
		*http_header = ptr;
	} else {
		debug_log(DEBUG_ERROR, "GET HTTP HEADER token not exit.\n");
		goto fail;
	}
	
	if (ptr = strstr(getbuf, CALLBACK_TOKEN)) {
		*jquery = ptr + strlen(CALLBACK_TOKEN);
	} else {
		debug_log(DEBUG_ERROR, "GET callback token not exit.\n");
		goto fail;
	}

	if (ptr = strchr(*jquery, ' ')) {	//从左向右找& 找到&后改为'\0'
		*ptr = '\0';
	} else {
		debug_log(DEBUG_ERROR, "download callback str end not exist. \n");
		goto fail;
	}
		
	if (ptr = strstr(getbuf, URL_TOKEN) ) {
		*url = ptr + strlen(URL_TOKEN);
	} else {
		debug_log(DEBUG_ERROR, "download url not exist.\n");
		goto fail;
	}

	if (ptr = strchr(*url, '&')) {
		*ptr = '\0';//截取需要下载的url
		
		ptr = strrchr(*url, '/');
		if (NULL != ptr) {
			*filename = ptr+1;	//截取下载的文件名
		} else {
			//编码问题？？
			goto fail;
		}
	} else {
		debug_log(DEBUG_ERROR, "download url end not exist .\n");
		goto fail;
	}

	return 0;
	
fail:
	return -1;
}

#define FIRMWARE_TYPE_TRANS 	"trans"
#define FIRMWARE_TYPE_OPENWRT 	"openwrt"
#define FIRMWARE_TYPE_UBOOT 	"uboot"

#define HLK_PRODUCT_TYPE_7688A 	"7688A"
#define HLK_PRODUCT_TYPE_7688AS "7688AS"
#define HLK_PRODUCT_TYPE_7628N 	"7628N"
#define HLK_PRODUCT_TYPE_7628NS "7688NS"
#define HLK_PRODUCT_TYPE_7628D 	"7628D"
#define HLK_PRODUCT_TYPE_RM04N 	"RM04N"
#define HLK_PRODUCT_TYPE_RM28E 	"RM28E"
#define HLK_PRODUCT_TYPE_GD01	"GD01"
#define HLK_PRODUCT_TYPE_7621	"7621"

enum firmware_type update_firmware_type(void)
{
	if (strstr(chipname, "MT7621")) {
		if (!strstr(g_update_info->filename, HLK_PRODUCT_TYPE_7621)) {
			return HLK_FIRMWARE_UNKNOWN;
		}
	} else if (strstr(chipname, "MT7628")) {
		if (strstr(g_update_info->filename, HLK_PRODUCT_TYPE_7621)) {
			return HLK_FIRMWARE_UNKNOWN;
		}
	} else if (strstr(chipname, "MT7688")) {
		if (strstr(g_update_info->filename, HLK_PRODUCT_TYPE_7621)) {
			return HLK_FIRMWARE_UNKNOWN;
		}
	}

	if (strstr(g_update_info->filename, FIRMWARE_TYPE_TRANS)) {	//透传
		strcpy(g_update_info->firmware_type, FIRMWARE_TYPE_TRANS);
		if (strstr(g_update_info->filename, HLK_PRODUCT_TYPE_7688AS)) {
			return HLK_FIRMWARE_TRANS_7688AS;
		} else if (strstr(g_update_info->filename, HLK_PRODUCT_TYPE_7688A)) {
			return HLK_FIRMWARE_TRANS_7688A;
		} else if (strstr(g_update_info->filename, HLK_PRODUCT_TYPE_7628NS)) {
			return HLK_FIRMWARE_TRANS_7628NS;
		} else if (strstr(g_update_info->filename, HLK_PRODUCT_TYPE_7628N)) {
			return HLK_FIRMWARE_TRANS_7628N;
		} else if (strstr(g_update_info->filename, HLK_PRODUCT_TYPE_7628D)) {
			return HLK_FIRMWARE_TRANS_7628D;
		} else if (strstr(g_update_info->filename, HLK_PRODUCT_TYPE_RM04N)) {
			return HLK_FIRMWARE_TRANS_RM04N;
		} else if (strstr(g_update_info->filename, HLK_PRODUCT_TYPE_RM28E)) {
			return HLK_FIRMWARE_TRANS_RM28E;
		} else if (strstr(g_update_info->filename, HLK_PRODUCT_TYPE_7621)) {
			return HLK_FIRMWARE_TRANS_7621;
		} else {
			return HLK_FIRMWARE_UNKNOWN;
		}

	} else if (strstr(g_update_info->filename, FIRMWARE_TYPE_OPENWRT)) {
		//升级透传 升完写密钥
		strcpy(g_update_info->firmware_type, FIRMWARE_TYPE_OPENWRT);
		if (strstr(g_update_info->filename, HLK_PRODUCT_TYPE_7688AS)) {
			return HLK_FIRMWARE_OPENWRT_7688AS;
		} else if (strstr(g_update_info->filename, HLK_PRODUCT_TYPE_7688A)) {
			return HLK_FIRMWARE_OPENWRT_7688A;
		} else if (strstr(g_update_info->filename, HLK_PRODUCT_TYPE_7628NS)) {
			return HLK_FIRMWARE_OPENWRT_7628NS;
		} else if (strstr(g_update_info->filename, HLK_PRODUCT_TYPE_7628N)) {
			return HLK_FIRMWARE_OPENWRT_7628N;
		} else if (strstr(g_update_info->filename, HLK_PRODUCT_TYPE_7628D)) {
			return HLK_FIRMWARE_OPENWRT_7628D;
		} else if (strstr(g_update_info->filename, HLK_PRODUCT_TYPE_RM28E)) {
			return HLK_FIRMWARE_OPENWRT_RM28E;
		} else if (strstr(g_update_info->filename, HLK_PRODUCT_TYPE_GD01)) {
			return HLK_FIRMWARE_OPENWRT_GD01;
		} else if (strstr(g_update_info->filename, HLK_PRODUCT_TYPE_7621)) {
			return HLK_FIRMWARE_OPENWRT_7621;
		} else {
			return HLK_FIRMWARE_UNKNOWN;
		}

	} else if (strstr(g_update_info->filename, FIRMWARE_TYPE_UBOOT)) {
		strcpy(g_update_info->firmware_type, FIRMWARE_TYPE_UBOOT);
		if (strstr(g_update_info->filename, HLK_PRODUCT_TYPE_7688AS)) {
			return HLK_FIRMWARE_UBOOT_7688AS;
		} else if (strstr(g_update_info->filename, HLK_PRODUCT_TYPE_7688A)) {
			return HLK_FIRMWARE_UBOOT_7688A;
		} else if (strstr(g_update_info->filename, HLK_PRODUCT_TYPE_7628NS)) {
			return HLK_FIRMWARE_UBOOT_7628NS;
		} else if (strstr(g_update_info->filename, HLK_PRODUCT_TYPE_7628N)) {
			return HLK_FIRMWARE_UBOOT_7628N;
		} else if (strstr(g_update_info->filename, HLK_PRODUCT_TYPE_7628D)) {
			return HLK_FIRMWARE_UBOOT_7628D;
		} else if (strstr(g_update_info->filename, HLK_PRODUCT_TYPE_RM28E)) {
			return HLK_FIRMWARE_UBOOT_RM28E;
		} else if (strstr(g_update_info->filename, HLK_PRODUCT_TYPE_GD01)) {
			return HLK_FIRMWARE_UBOOT_GD01;
		} else if (strstr(g_update_info->filename, HLK_PRODUCT_TYPE_7621)) {
			return HLK_FIRMWARE_UBOOT_7621;
		} else {
			return HLK_FIRMWARE_UNKNOWN;
		}
	} else if (strstr(g_update_info->filename, "image")) {
		strcpy(g_update_info->firmware_type, "image");
		if (g_update_info->Firmware_Length <= 1024*1024*8) {
			return HLK_FIRMWARE_IMAGE_8M;
		} else if (g_update_info->Firmware_Length <= 1024*1024*16) {
			return HLK_FIRMWARE_IMAGE_16M;
		} else if (g_update_info->Firmware_Length <= 1024*1024*32) {
			return HLK_FIRMWARE_IMAGE_32M;
		} else {
			return HLK_FIRMWARE_UNKNOWN;
		}
	} else if (strstr(g_update_info->filename, "uboot-env")) {
		strcpy(g_update_info->firmware_type, "uboot-env");
	}
}

static int firmware_size_is_64k_align(int filelength)
{
	return (filelength%65536 == 0);
}

void trans_firmware_proc(struct update_info *update_info)
{
	if (0 == strcmp(update_info->firmware_type, FIRMWARE_TYPE_TRANS) ) {
		system("ser2net_write_key_8M_Flash");
	}

	return;
}

//线程处理
void *firmware_update(void * arg)
{
	long FileLength = 0;
	unsigned long ratio;
	struct stat stat_s;
	int flag = 0;
	int ret = -1;
	int pid;
	time_t cur_time;
	char command[64] = {0};
	char file_md5[64];
	char calc_md5[64];
	char url[1024];
	int update_ratio = 0;

	if (g_update_info != NULL)
		strcpy(url, g_update_info->url);
	else
		goto end;
	
	debug_log(DEBUG_DEBUG, "Firmware Name:%s", g_update_info->filename);
	g_update_info->firmwaretype = update_firmware_type();

	if (HLK_FIRMWARE_UNKNOWN == g_update_info->firmwaretype) {
		g_update_info->error_code = Error_UpdateGetFirmwareTypeErr;
		goto update_end;
	}

	http_get_download_file_length(url, &FileLength);

	if (0 == FileLength) {
		debug_log(DEBUG_TRACE, "Get FileLength Fail %s", url);
		g_update_info->error_code = Error_UpdateGetFirmLengthFail;
		pthread_cond_signal(&update_cond);
		goto update_end;
	} else if (!firmware_size_is_64k_align(FileLength)) {	//判断 固件是否64K对齐
		debug_log(DEBUG_TRACE, "Get FileLength %x", FileLength);
		g_update_info->error_code = Error_UpdateGetFirmLength64KAlign;
		pthread_cond_signal(&update_cond);
		goto update_end;
	}

	pid = fork();
	if (-1 == pid) {
		g_update_info->error_code = Error_UpdateCreateDownloadThreadFail;
		pthread_cond_signal(&update_cond);
		goto update_end;
	} else if (pid == 0) {  
		debug_log(DEBUG_TRACE, "Start Download Firmware");
		char * argv[] = {"wget", url, "-P", "/tmp/", "-O", FIRMWARE_PATH, NULL};
		if (execvp("/usr/bin/wget", argv) != 0) {
			debug_log(DEBUG_ERROR, "execlp failed %n\n", errno);
			g_update_info->error_code = Error_DownloadProcessCreateFail;
			//pthread_cond_signal(&update_cond);
			exit(-1);
		}
	}
	pthread_cond_signal(&update_cond);
	
	g_update_info->Firmware_Length = FileLength;
	g_update_info->download_pid = pid;
	g_update_info->startTime = time(NULL);
	g_update_info->timeout = g_update_info->startTime+1800;
	g_update_info->download_ratio = 0;
	
	//led_ctrl_send_msg(NET_COMMUNICATING, LED_PRI_UPDATE, LED_PRI_UPDATE);

	while (1) {
		if (100 == g_update_info->download_ratio) {
			//升级固件中,升级固件的进度 是粗略计算， 由一次升级的时间来判断进度达到了多少
			if (0 == PidIsRun(g_update_info->update_pid) ) { //升级进程存在
				update_ratio = g_update_info->update_ratio; update_ratio++;
				if (50 == update_ratio)  {
					update_ratio--;
				}
				g_update_info->update_ratio = update_ratio;
			} else {
				sprintf(command, "rm -f %s", FIRMWARE_PATH);
				system(command);
				//检查烧录后的 MD5
				ret = flash_md5_check(g_update_info->file_md5);
				if (ret != 0) {
					break;
				}
				trans_firmware_proc(g_update_info);
				update_ratio = 50;
				break;
			}
			
		} else {
			if (0 == stat(FIRMWARE_PATH, &stat_s)) {	//固件存在
				g_update_info->current_length = stat_s.st_size;
				g_update_info->download_ratio = (unsigned long long) (100ULL * (unsigned long long)(g_update_info->current_length) / (unsigned long long)g_update_info->Firmware_Length);
			}
			
			if (PidIsRun(g_update_info->download_pid) == 0) {	//下载进程存在
				flag = 1;
			}
			
			if (!flag && (g_update_info->download_ratio != 100) ) { //下载进程已退出 且固件未下载完成
				g_update_info->error_code = Error_UpdateDownloadFail;
				goto update_end;
			}

			if ( g_update_info->timeout < time(NULL) && (g_update_info->download_ratio != 100) ) {	//下载固件超时 且固件未下载完成
				debug_log(DEBUG_ERROR, "download timeout.\n");
				g_update_info->error_code = Error_UpdateDownloadtimeout;
				goto update_end;
			}

			if (100 == g_update_info->download_ratio) {
				debug_log(DEBUG_TRACE, "Firmware download success And Start Update Firmware\n");
				//解密固件：
				#if 0
				if (firmware_get_version(g_update_info->update_version) < 0 ) {
					g_update_info->error_code = Error_UpdateFirmwareGetVersionFail;
					goto update_end;
				}
				
				debug_log(DEBUG_TRACE, "FIRMWARE VERSION :%s", g_update_info->update_version);

				if (firmware_get_md5(g_update_info->file_md5) < 0) {
					g_update_info->error_code = Error_UpdateFirmwareGetMd5Fail;
					goto update_end;
				}
				#endif

				
				do {
					firmware_calc_md5(g_update_info->file_md5, FIRMWARE_PATH);
					//syslog(LOG_DEBUG, "Md5 Size:%d - %s EndStr:%x", strlen(md5), md5, (unsigned char)md5[strlen(md5)-1]);
					
					if (strlen(g_update_info->file_md5) == 33) {
						break;
					}
					g_update_info->file_md5[0] = '\0';
				} while (1);	//防止获取MD5失败， 不可能获取不到MD5得

				#if 0
				if (firmware_calc_md5(g_update_info->file_md5, FIRMWARE_PATH) < 0) {
					g_update_info->error_code = Error_UpdateFirmwareCalcMd5Fail;
					goto update_end;
				}
				#endif
				debug_log(DEBUG_TRACE, "File Md5 :%s", g_update_info->file_md5);

				//不做加密处理
				#if 0
				if (firmware_decrypt() < 0) {
					g_update_info->error_code = Error_UpdateFirmwareDecryptFail;
					goto update_end;
				}
				#endif

				#if 0
				if (firmware_calc_md5(calc_md5) < 0) {
					g_update_info->error_code = Error_UpdateFirmwareCalcMd5Fail;
					goto update_end;
				}
				
				debug_log(DEBUG_TRACE, "Calc Md5 :%s", calc_md5);

				if (firmware_md5_check(file_md5, calc_md5) < 0) {
					debug_log(DEBUG_TRACE, "MD5 Fail.\n");
					g_update_info->error_code = Error_UpdateFirmwareMd5NotMatch;
					goto update_end;
				}
				#endif

				#if 0
				if (firmware_check() < 0) {
					g_update_info->error_code = Error_UpdateFirmwareIllagle;
					goto update_end;
				}
				#endif

				//开始升级
				debug_log(DEBUG_ERROR, "Parent g_update_info->firmwaretype %d\n", g_update_info->firmwaretype);
				pid = vfork();
				if (-1 == pid) {
					debug_log(DEBUG_ERROR, "Fork Fail.");
					g_update_info->error_code = Error_UpdateDownloadFail;
					goto update_end;
				} else if (pid == 0) {
					char cmd_buf[256] = {0};
					debug_log(DEBUG_ERROR, "Child g_update_info->firmwaretype %d\n", g_update_info->firmwaretype);
					switch (g_update_info->firmwaretype) {
						case HLK_FIRMWARE_TRANS_7688A:
						case HLK_FIRMWARE_TRANS_GD01:
						case HLK_FIRMWARE_TRANS_7628N:
						case HLK_FIRMWARE_TRANS_7688AS:
						case HLK_FIRMWARE_TRANS_7628NS:
						case HLK_FIRMWARE_TRANS_7628D:
						case HLK_FIRMWARE_TRANS_RM04N:
						case HLK_FIRMWARE_TRANS_RM28E:
							{
								debug_log(DEBUG_TRACE, "Update Trans");
								char * argv[] = {"mtd_write", "write", FIRMWARE_PATH, "Kernel", NULL};
								if (execvp("/bin/mtd_write", argv) != 0) {
									debug_log(DEBUG_ERROR, "execlp failed %d\n", errno);
								}
							} 
							break;
						case HLK_FIRMWARE_OPENWRT_7688A:
						case HLK_FIRMWARE_OPENWRT_7688AS:
						case HLK_FIRMWARE_OPENWRT_7628N:
						case HLK_FIRMWARE_OPENWRT_7628NS:
						case HLK_FIRMWARE_OPENWRT_7628D:
						case HLK_FIRMWARE_OPENWRT_RM28E:
						case HLK_FIRMWARE_OPENWRT_GD01:
						case HLK_FIRMWARE_OPENWRT_7621:
							{
								debug_log(DEBUG_TRACE, "Update Openwrt");
								char * argv[] = {"mtd_write", "write", FIRMWARE_PATH, "Kernel", NULL};
								if (execvp("/bin/mtd_write", argv) != 0) {
									debug_log(DEBUG_ERROR, "execlp failed %d\n", errno);
								}
							} 
							break;
							
						case HLK_FIRMWARE_UBOOT_7688A:
						case HLK_FIRMWARE_UBOOT_7688AS:
						case HLK_FIRMWARE_UBOOT_7628N:
						case HLK_FIRMWARE_UBOOT_7628NS:
						case HLK_FIRMWARE_UBOOT_7628D:
						case HLK_FIRMWARE_UBOOT_RM04N:
						case HLK_FIRMWARE_UBOOT_RM28E:
						case HLK_FIRMWARE_UBOOT_GD01:
						case HLK_FIRMWARE_UBOOT_7621:
							{
								debug_log(DEBUG_TRACE, "Update Uboot");
								char * argv[] = {"mtd_write", "write", FIRMWARE_PATH, "Bootloader", NULL};
								if (execvp("/bin/mtd_write", argv) != 0) {
									debug_log(DEBUG_ERROR, "execlp failed %d\n", errno);
								}
							}
							break;
							
						case HLK_FIRMWARE_IMAGE_8M:
						case HLK_FIRMWARE_IMAGE_16M:
						case HLK_FIRMWARE_IMAGE_32M:
							{
								char cmd_buf[256] = {0};
								debug_log(DEBUG_TRACE, "Update Image");
								//保存factory分区
								sprintf(cmd_buf, "dd if=/dev/mtd3 of=%s bs=64k", FACTORY_PATH);
								system(cmd_buf);
								
								char * argv[] = {"mtd_write", "write", FIRMWARE_PATH, "ALL", NULL};
								if (execvp("/bin/mtd_write", argv) != 0) {
									debug_log(DEBUG_ERROR, "execlp failed %d\n", errno);
								}
							}
							break;
						case HLK_FIRMWARE_UBOOT_ENV:
							{
								debug_log(DEBUG_TRACE, "Update Uboot-Env");
								char * argv[] = {"mtd_write", "write", FIRMWARE_PATH, "Config", NULL};
								if (execvp("/bin/mtd_write", argv) != 0) {
									debug_log(DEBUG_ERROR, "execlp failed %d\n", errno);
								}
							}
							break;
						default:
							debug_log(DEBUG_TRACE, "Unknown Firmware");
							break;
					}
					
					exit(0);
				}
				
				g_update_info->update_pid = pid;
				g_update_info->updateTime = time(NULL)+FIRMWARE_UPDATE_TIME;
			}
		}
		
		sleep(1);
	}
	
update_end:
	if (g_update_info) {
		if (g_update_info->download_pid != 0) {
			
			debug_log(DEBUG_TRACE, "Kill Download Process");
			sprintf(command, "kill -9 %d > /dev/null 2>&1", g_update_info->download_pid);
			system(command);
		}
	}


	if (g_update_info)
		g_update_info->update_ratio = update_ratio;
	debug_log(DEBUG_TRACE, "Update Over Delete Firmware");

	//led_ctrl_send_msg(NET_NO_COMMUNICAT, LED_PRI_UPDATE, LED_PRI_HTTPSERVER);

end:
	pthread_exit(NULL);

	return NULL;
}


void update_method(char *http_request, cJSON *json, char **jquery, char **http_header)
{
	int ret;
	char *url = NULL;
	char *filename = NULL;
	pthread_t update_tid;
	
	ret = update_url_parse(http_request, &url, jquery, http_header, &filename);
	if (ret < 0) {
		debug_log(DEBUG_ERROR, "Parse Update Method Failed.\n");
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");
		cJSON_Error(json, Error_UpdateMethod, jquery);
		goto end;
	}
	
	debug_log(DEBUG_TRACE, "url:\n%s\n", url);
	debug_log(DEBUG_TRACE, "filename:\n%s\n", filename);
	debug_log(DEBUG_TRACE, "jquery:\n%s\n", *jquery);
	debug_log(DEBUG_TRACE, "http_header:\n%s\n", *http_header);
	
	if (pthread_mutex_trylock(&update_lock)) {
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");
		cJSON_Error(json, Error_Updating);
		goto end;
	}

	//开启 固件更新线程
	g_update_info = malloc(sizeof(struct update_info));
	memset(g_update_info, 0, sizeof(struct update_info));
	strcpy(g_update_info->url, url);
	strcpy(g_update_info->filename, filename);
	pthread_create(&update_tid, NULL, firmware_update, (void *)g_update_info);
	(void)pthread_detach(update_tid);
	pthread_cond_wait(&update_cond, &update_lock);
		
	cJSON_AddStringToObject(json, "msg", "OK");
	cJSON_AddStringToObject(json, "status", "true");
	
end:
	return;
}

int update_init(void)
{
	pthread_mutex_init(&update_lock, NULL);
	pthread_cond_init(&update_cond, NULL);
}

int updateQuery_url_parse(char *getbuf, char **jquery, char **http_header)
{
	char *ptr;

	if (ptr = strstr(getbuf, HTTP_HEADER_TOKEN)) {
		*http_header = ptr;
	} else {
		debug_log(DEBUG_ERROR, "GET HTTP HEADER token not exit.\n");
		goto fail;
	}
	
	if (ptr = strstr(getbuf, CALLBACK_TOKEN)) {
		*jquery = ptr + strlen(CALLBACK_TOKEN);
	} else {
		debug_log(DEBUG_ERROR, "GET callback token not exit.\n");
		goto fail;
	}

	if (ptr = strchr(*jquery, ' ')) {	//从左向右找& 找到&后改为'\0'
		*ptr = '\0';
	} else {
		debug_log(DEBUG_ERROR, "download callback str end not exist. \n");
		goto fail;
	}

	return 0;
	
fail:
	return -1;
}

void update_CJSON_proc(int status, cJSON *json, unsigned long processbar)
{
	cJSON *result = cJSON_CreateObject();
	
	cJSON_AddStringToObject(json, "msg", "OK");
	cJSON_AddStringToObject(json, "status", "true");
	
	if (status) {
		cJSON_AddNumberToObject(result, "hasTask", 1);
		cJSON_AddNumberToObject(result, "updateprocessbar", processbar);
		//cJSON_AddStringToObject(result, "updateversion", g_update_info->update_version);
		
	} else {
		cJSON_AddNumberToObject(result, "hasTask", 0);
		cJSON_AddNumberToObject(result, "updateprocessbar", processbar);
	}
	
	cJSON_AddItemToObject(json, "result", result);
}


void UpdateQuery_method(char *http_request, cJSON *json, char **jquery, char **http_header)
{
	int ret = 0;
	unsigned long processbar = 0;
	int query_ret = 0;
	cJSON *result = NULL;
	
	ret = updateQuery_url_parse(http_request, jquery, http_header);
	if (ret < 0) {
		debug_log(DEBUG_ERROR, "Parse UpdateQuery Method Failed.\n");
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");
		cJSON_Error(json, Error_UpdateQueryMethod, jquery);
		return;
	}
	
	debug_log(DEBUG_TRACE, "jquery:\n%s\n", *jquery);
	debug_log(DEBUG_TRACE, "http_header:\n%s\n", *http_header);
	
	if (pthread_mutex_trylock(&update_lock)) {	//获取不到锁 说明正处于固件更新中
		if ( (query_ret = firmware_update_query(&processbar)) != 0 ) {
			debug_log(DEBUG_ERROR, "firmware_query Failed.\n");
			cJSON_AddStringToObject(json, "msg", "OK");
			cJSON_AddStringToObject(json, "status", "fail");
			cJSON_Error(json, query_ret);
		} else {
			update_CJSON_proc(1, json, processbar);
		}
		
		if ( (100 == processbar) || query_ret != 0) {
			free(g_update_info); g_update_info = NULL;
			pthread_mutex_unlock(&update_lock);
		}
		
	} else {
		update_CJSON_proc(0, json, processbar);
		pthread_mutex_unlock(&update_lock);
	}
	
	return;
}


int hlk_factory_update(char *recv_buf, char **json_str)
{
	int ret = 0;
	char *url = NULL;
	char *filename = NULL;
	char *seg = NULL;
	char *json_ptr = NULL;
	cJSON *result = cJSON_CreateObject();
	
	if ( pthread_mutex_trylock(&update_lock)) {	//获取不到锁
		debug_log(DEBUG_ERROR, "Updating.\n");
		cJSON_AddStringToObject(result, FIRMWARE_UPDATE_STATUS_KEY, "Updating");

		ret = -1;
		goto end;
	}
	
	//开启 固件更新线程
	url = strchr(recv_buf, ':')+1;
	g_update_info = malloc(sizeof(struct update_info));
	memset(g_update_info, 0, sizeof(struct update_info));
	
	seg = strrchr(url, '\r');
	if (seg != NULL) {
		*seg = '\0';
	} 
	seg = strrchr(url, '\n');
	if (seg != NULL) {
		*seg = '\0';
	}
	g_update_info->url[0] = '\0';
	strcpy(g_update_info->url, url);
	
	filename = strrchr(url, '/')+1;
	strcpy(g_update_info->filename, filename);
	pthread_create(&g_update_info->update_tid, NULL, firmware_update, (void *)g_update_info);
	(void)pthread_detach(g_update_info->update_tid);
	pthread_cond_wait(&update_cond, &update_lock);
	debug_log(DEBUG_ERROR, "StartUpdate.\n");

	cJSON_AddStringToObject(result, FIRMWARE_UPDATE_STATUS_KEY, "StartUpdate");

	ret = 0;
end:
	json_ptr = cJSON_Print(result);
	cJSON_Delete(result);
	*json_str = malloc(strlen(json_ptr)+strlen("\r\n")+1);
	strcpy(*json_str, json_ptr);
	strcat(*json_str, "\r\n");
	
	return ret;
}

int is_hardware_error(int query_ret)
{
	switch (query_ret) {
		case Error_UpdateFirmwareMd5NotMatch:
		case Error_UpdateNotRestoreFactory:
			return 1;
			break;
		default:
			return 0;
			break;
	}

	return 0;
}


#define UPDATE_ALLOW_FAIL_COUNT 0
int g_update_count = 0;	//允许升级次数，超出则断开连接 不再接受升级
int update_process_get(char **json_str)
{
	int ret = -1;
	int query_ret = 0;
	cJSON *result = cJSON_CreateObject();
	char *json_ptr = NULL;
	unsigned long processbar;

	do {
		if (pthread_mutex_trylock(&update_lock)) {	//获取不到锁 说明正处于固件更新中
			query_ret = firmware_update_query(&processbar);
			//debug_log(DEBUG_TRACE, "Update Res:  Process:%d query_ret:%d", processbar, query_ret);
			
			if ( (100 == processbar) || (query_ret != 0)) {
				pthread_mutex_unlock(&update_lock);
				if (query_ret != 0) {
					if (!is_hardware_error(query_ret) || g_update_count++ < UPDATE_ALLOW_FAIL_COUNT) {
						cJSON_AddStringToObject(result, FIRMWARE_UPDATE_STATUS_KEY, "UpdateFail");
						cJSON_AddStringToObject(result, FIRMWARE_UPDATE_FIRMWARE_TYPE, g_update_info->firmware_type);
						cJSON_AddNumberToObject(result, FIRMWARE_UPDATE_FAIL_REASON, query_ret);
						debug_log(DEBUG_TRACE, "Update Fail Error Code:%d", query_ret);
						ret = -1;
					} else {
						cJSON_AddStringToObject(result, FIRMWARE_UPDATE_STATUS_KEY, "HardWareError");
						cJSON_AddStringToObject(result, FIRMWARE_UPDATE_FIRMWARE_TYPE, g_update_info->firmware_type);
						debug_log(DEBUG_TRACE, "Update Fail Error Code:%d", query_ret);
						ret = -2;
					}
					break;
				}
			}
			cJSON_AddStringToObject(result, FIRMWARE_UPDATE_STATUS_KEY, "Updating");
			cJSON_AddNumberToObject(result, FIRMWARE_UPDATE_PROCESS_BAR_KEY, processbar);
			
			cJSON_AddStringToObject(result, FIRMWARE_UPDATE_FIRMWARE_TYPE, g_update_info->firmware_type);
	 		//debug_log(DEBUG_TRACE, "Updating");
			ret = 0;
		} else {
			g_update_count = 0;
			if (g_update_info->error_code != 0) {
				debug_log(DEBUG_TRACE, "Update Fail");
				cJSON_AddStringToObject(result, FIRMWARE_UPDATE_STATUS_KEY, "UpdateFail");
				cJSON_AddStringToObject(result, FIRMWARE_UPDATE_FIRMWARE_TYPE, g_update_info->firmware_type);
				cJSON_AddNumberToObject(result, FIRMWARE_UPDATE_FAIL_REASON, query_ret);
			} else {
				cJSON_AddStringToObject(result, FIRMWARE_UPDATE_STATUS_KEY, "UpdateSuccess");
				cJSON_AddStringToObject(result, FIRMWARE_UPDATE_FIRMWARE_TYPE, g_update_info->firmware_type);
				debug_log(DEBUG_TRACE, "Update Ok");
			}
			
			free(g_update_info); g_update_info = NULL;
			pthread_mutex_unlock(&update_lock);
			ret = 1;
		}
	} while (0);
	
	json_ptr = cJSON_Print(result);
	cJSON_Delete(result);

	*json_str = malloc(strlen(json_ptr)+strlen("\r\n")+1);
	strcpy(*json_str, json_ptr);
	strcat(*json_str, "\r\n");
	
	return ret;
}

