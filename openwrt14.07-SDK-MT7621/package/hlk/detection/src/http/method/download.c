#include <stdio.h>
#include <string.h>
#include <stdarg.h>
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

#include <sys/ioctl.h>
#include <sys/types.h>
#include <sys/socket.h>

#include "cJSON.h"
#include "led.h"
#include "common.h"
#include "http_server.h"

//下载锁
pthread_mutex_t donwload_lock;
pthread_cond_t download_cond;
struct download_info *info = NULL;

pthread_mutex_t is_donwloading_lock;
int download_status = 0;	//0 未下载， 1 正在下载

struct download_param {
	char *url;
	char *dir;
	char *filename;
	char *resId;
	char mount_point[256];
};

int is_downloading(void)
{
	int res ; 
	pthread_mutex_lock(&is_donwloading_lock);
	res = download_status;
	pthread_mutex_unlock(&is_donwloading_lock);

	return res;
}

int download_query(unsigned long *ratio)
{
	if (NULL == info) {
		return Error_NotDownload;
	}

	//查询固件是否下载完成
	*ratio = info->rate;
	//debug_log(DEBUG_TRACE, "Download Ratio:%d ", info->rate);

	return info->error;
}

int download_start(char *url, char *mount_point, char *dir, char *filename, char *resId)
{
	int ret = Error_OK;
	FILE *pp;
	pid_t pid;
	
	pthread_t down_tid;
	char command[512];
	long FileLength = 0;

	http_get_download_file_length(url, &FileLength);

	if (0 == FileLength) {
		return -1;
	}
	
	memset(info, 0, sizeof(struct download_info));

	strcpy(info->filepath, mount_point);
	strcat(info->filepath, "/");
	strcat(info->filepath, dir);
	strcat(info->filepath, "/");
	strcat(info->filepath, filename);

	strcpy(info->tmp_filepath, mount_point);
	strcat(info->tmp_filepath, "/");
	strcat(info->tmp_filepath, dir);
	strcat(info->tmp_filepath, "/");
	strcat(info->tmp_filepath, filename);
	strcat(info->tmp_filepath, ".tmp");

	pid = fork();
	if (-1 == pid) {
		//error
		return -1;
	} else if (pid == 0) {  
		//sub process 子进程 启动下载进程
		//处理 文件锁文件， 防止wget长时间不退出 而父进程遇到bug 退出导致 文件锁无法解锁导致无法再次拉起server
		char * argv[] = {"wget", url, "-P", command, "-O", info->tmp_filepath, NULL};
		if (execvp("/usr/bin/wget", argv) != 0) {
			debug_log(DEBUG_ERROR, "execlp failed %n\n", errno);
		}
	} 

	//客户端主动取
	info->download_pid = pid;	//下载进程PID
	info->FileLength = FileLength;
	info->startTime = time(NULL);
	info->timeout = info->startTime+7200;
	info->resId = atoi(resId);

	debug_log(DEBUG_INFO, "Parent: ChildPid:%d FileLength:%d\n", pid, FileLength);

	led_ctrl_send_msg(NET_COMMUNICATING, LED_PRI_DOWNLOADING, LED_PRI_DOWNLOADING);	//下载 
	
	//创建线程监听下载进度并上报

	return ret;
}

void download_stop(void)
{
	char command[64];
	
	if (info->download_pid == 0) {
		return;
	}
	
	sprintf(command, "kill -9 %d", info->download_pid);
	system(command);

	unlink(info->tmp_filepath); //下载失败才删除文件
	
	memset(info, 0, sizeof(struct download_info));

	return;
}

int download_url_parse(char *getbuf, char **url, char **dir, char **jquery, char **http_header, char **filename, char ** resId)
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

	if (ptr = strstr(*url+strlen(*url)+1, DIR_TOKEN)) {
		*dir = ptr + strlen(DIR_TOKEN);
	} else {
		debug_log(DEBUG_ERROR, "download dir not exit.\n");
		goto fail;
	}
	
	if (ptr = strchr(*dir, '&')) {	//从左向右找& 找到&后改为'\0'
		*ptr = '\0';//截取需要下载的url
	} else {
		debug_log(DEBUG_ERROR, "download dir str end not exist. \n");
		goto fail;
	}

	if (ptr = strstr(*dir+strlen(*dir)+1, DOWNLOAD_REV_ID_TOKEN)) {
		*resId = ptr + strlen(DOWNLOAD_REV_ID_TOKEN);
	} else {
		debug_log(DEBUG_ERROR, "download resId not exit.\n");
		goto fail;
	}
	
	if (ptr = strchr(*resId, '&')) {	//从左向右找& 找到&后改为'\0'
		*ptr = '\0';
	} else {
		debug_log(DEBUG_ERROR, "download resId str end not exist. \n");
		goto fail;
	}

	return 0;
	
fail:
	return -1;
}

#if 0
void download_method(char *http_request, cJSON *json, char **jquery, char **http_header)
{
	int ret;
	char *url = NULL, *dir = NULL;
	char *filename = NULL;
	char *resId = NULL;
	
	ret = download_url_parse(http_request, &url, &dir, jquery, http_header, &filename, &resId);
	if (ret < 0) {
		debug_log(DEBUG_ERROR, "Parse download Method Failed.\n");
		//制造一个jquery
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");
		cJSON_Error(json, Error_DownloadMethod, jquery);
		goto end;
	}
	
	if (g_update_time) {
		gettimeofday(&g_tv, NULL);
		g_time_stop = g_tv.tv_sec*1000 + g_tv.tv_usec/1000;
		g_time2 = g_time_stop - g_time_start;
	}

	debug_log(DEBUG_TRACE, "url:\n%s\n", url);
	debug_log(DEBUG_TRACE, "filename:\n%s\n", filename);
	debug_log(DEBUG_TRACE, "dir:\n%s\n", dir);
	debug_log(DEBUG_TRACE, "resId:\n%s\n", resId);
	debug_log(DEBUG_TRACE, "jquery:\n%s\n", *jquery);
	debug_log(DEBUG_TRACE, "http_header:\n%s\n", *http_header);
	
	if ( (ret = CheckReadPen(g_mount_point, g_file_system_type)) != 0) {
		debug_log(DEBUG_ERROR, "ReadPen has not mounted to MT7628.\n");
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");
		cJSON_Error(json, Error_Mount, ret);
		goto end;
	}
	
	if (g_update_time) {
		gettimeofday(&g_tv, NULL);
		g_time_stop = g_tv.tv_sec*1000 + g_tv.tv_usec/1000;
		g_time3 = g_time_stop - g_time_start;
	}
	
	if (check_dir(dir, g_mount_point, 1) != 0) {
		debug_log(DEBUG_ERROR, "DIR Failed.\n");
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");
		cJSON_Error(json, Error_Dir);
		goto end;
	}
	
	if (g_update_time) {
		gettimeofday(&g_tv, NULL);
		g_time_stop = g_tv.tv_sec*1000 + g_tv.tv_usec/1000;
		g_time4 = g_time_stop - g_time_start;
	}
	
	debug_log(DEBUG_TRACE, "%s %d f:%s m:%s d:%s\n", __FUNCTION__, __LINE__, filename, g_mount_point, dir);

	//执行命令 用户查询进度条 开启下载线程 下载
	//文件名已存在 无法下载
	
	if (pthread_mutex_trylock(&donwload_lock)) {
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");
		cJSON_Error(json, Error_DownloadIng);
		goto end;
	}

	delfile(filename, g_mount_point, dir);
	
	if (g_update_time) {
		gettimeofday(&g_tv, NULL);
		g_time_stop = g_tv.tv_sec*1000 + g_tv.tv_usec/1000;
		g_time5 = g_time_stop - g_time_start;
	}

	if (download_start(url, g_mount_point, dir, filename, resId) != 0) {
		debug_log(DEBUG_ERROR, "download fail.\n");
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");
		cJSON_Error(json, Error_DownloadFail);
		if (pthread_mutex_trylock(&donwload_lock)) {
			debug_log(DEBUG_ERROR, "unlock download .\n");
			pthread_mutex_unlock(&donwload_lock);
		}
		goto end;
	}
	
	if (g_update_time) {
		gettimeofday(&g_tv, NULL);
		g_time_stop = g_tv.tv_sec*1000 + g_tv.tv_usec/1000;
		g_time6 = g_time_stop - g_time_start;
	}
	
	cJSON_AddStringToObject(json, "msg", "OK");
	cJSON_AddStringToObject(json, "status", "true");

end:
	if (g_update_time) {
		cJSON_AddNumberToObject(json, "time1", g_time1);
		cJSON_AddNumberToObject(json, "time2", g_time2);
		cJSON_AddNumberToObject(json, "time3", g_time3);
		cJSON_AddNumberToObject(json, "time4", g_time4);
		cJSON_AddNumberToObject(json, "time5", g_time5);
		cJSON_AddNumberToObject(json, "time6", g_time6);
	}
	
	return;
}
#else 
//线程处理
//创建线程监听下载进度并上报
void *download_thread(void * arg)
{
	int ret = Error_OK;
	FILE *pp;
	pid_t pid;
	
	pthread_t down_tid;
	char command[512];
	long FileLength = 0;
	int resId;
	int flag = 0;
	char url[256];
	struct stat stat_s;
	int ratio = 0;

	struct download_param *param = (struct download_param *)arg;
	
	debug_log(DEBUG_TRACE, "DOWNLOAD THREAD Start.\n");
	
	info = malloc(sizeof(struct download_info));
	memset(info, 0, sizeof(struct download_info));
	
	strcpy(info->filepath, param->mount_point);
	strcat(info->filepath, "/");
	strcat(info->filepath, param->dir);
	strcat(info->filepath, "/");
	strcat(info->filepath, param->filename);

	strcpy(info->tmp_filepath, param->mount_point);
	strcat(info->tmp_filepath, "/");
	strcat(info->tmp_filepath, param->dir);
	strcat(info->tmp_filepath, "/");
	strcat(info->tmp_filepath, param->filename);
	strcat(info->tmp_filepath, ".tmp");

	resId = atoi(param->resId);
	
	strcpy(url, (char *)param->url);
	
	pthread_cond_signal(&download_cond);
	debug_log(DEBUG_TRACE, "Continue Main Thread.\n");

	
	pthread_mutex_lock(&is_donwloading_lock);
	download_status = 1;
	pthread_mutex_unlock(&is_donwloading_lock);

	http_get_download_file_length(url, &FileLength);

	if (0 == FileLength) {
		info->error = Error_DownloadGetLengthFail;
		goto download_end;
	}

	pid = fork();
	if (-1 == pid) {
		//error
		info->error = Error_UpdateCreateDownloadThreadFail;
		goto download_end;
	} else if (pid == 0) {	
		//sub process 子进程 启动下载进程
		//处理 文件锁文件， 防止wget长时间不退出 而父进程遇到bug 退出导致 文件锁无法解锁导致无法再次拉起server
		char * argv[] = {"wget", url, "-P", command, "-O", info->tmp_filepath, NULL};
		if (execvp("/usr/bin/wget", argv) != 0) {
			debug_log(DEBUG_ERROR, "execlp failed %n\n", errno);
			info->error = Error_DownloadProcessCreateFail;
			goto download_end;
		}
	} 

	//客户端主动取
	info->download_pid = pid;	//下载进程PID
	info->FileLength = FileLength;
	info->startTime = time(NULL);
	info->timeout = info->startTime+7200;
	info->resId = resId;

	debug_log(DEBUG_INFO, "Parent: ChildPid:%d FileLength:%d\n", pid, FileLength);
	
	led_ctrl_send_msg(NET_COMMUNICATING, LED_PRI_DOWNLOADING, LED_PRI_DOWNLOADING);

	while (1) {		
		if (stat(info->tmp_filepath, &stat_s) == 0) {
			//debug_log(DEBUG_NOISE, "%s stat_s.st_size :%d\n", __FUNCTION__, stat_s.st_size);
			info->current_length = stat_s.st_size;
		}
		
		ratio = (unsigned long long) (100ULL * (unsigned long long)(info->current_length) / (unsigned long long)info->FileLength );	//更新进度条
		
		if (PidIsRun(info->download_pid) == 0) {
			flag = 1;
		}
		
		if (!flag && (ratio != 100) ) {
			info->error = Error_DownloadProcessHasQuit;
			goto download_end;
		}
		
		if ( info->timeout < time(NULL) && (ratio != 100) ) {
			debug_log(DEBUG_ERROR, "download timeout.\n");
			info->error = Error_DownloadTimeout;
			goto download_end;
		}
		
		if (100 == ratio) {
			debug_log(DEBUG_TRACE, "download success.\n");
			do_system("mv %s %s", info->tmp_filepath, info->filepath);
			do_system("sync");
			break;
		}

		info->rate = ratio;
		
		sleep(2);
	}
	
download_end:
	if (info && (info->download_pid != 0) ) {
		sprintf(command, "kill -9 %d", info->download_pid);
		system(command);
	}

	if (info &&  access(info->tmp_filepath, F_OK) == 0) {
		unlink(info->tmp_filepath);
	}

	if (info)
		info->rate = ratio;

	led_ctrl_send_msg(NET_NO_COMMUNICAT, LED_PRI_DOWNLOADING, LED_PRI_HTTPSERVER);
	
	pthread_mutex_lock(&is_donwloading_lock);
	download_status = 0;
	pthread_mutex_unlock(&is_donwloading_lock);

	pthread_exit(NULL);

	return NULL;
}


void download_method(char *http_request, cJSON *json, char **jquery, char **http_header)
{
	int ret;
	pthread_t download_tid;
	
	struct download_param param = {0};
	
	ret = download_url_parse(http_request, &param.url, &param.dir, jquery, http_header, &param.filename, &param.resId);
	if (ret < 0) {
		debug_log(DEBUG_ERROR, "Parse download Method Failed.\n");
		//制造一个jquery
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");
		cJSON_Error(json, Error_DownloadMethod, jquery);
		goto end;
	}
	
	if (g_update_time) {
		gettimeofday(&g_tv, NULL);
		g_time_stop = g_tv.tv_sec*1000 + g_tv.tv_usec/1000;
		g_time2 = g_time_stop - g_time_start;
	}

	debug_log(DEBUG_TRACE, "url:\n%s\n", param.url);
	debug_log(DEBUG_TRACE, "filename:\n%s\n", param.filename);
	debug_log(DEBUG_TRACE, "dir:\n%s\n", param.dir);
	debug_log(DEBUG_TRACE, "resId:\n%s\n", param.resId);
	//debug_log(DEBUG_TRACE, "jquery:\n%s\n", *jquery);
	//debug_log(DEBUG_TRACE, "http_header:\n%s\n", *http_header);
	
	if ( (ret = CheckReadPen(param.mount_point, g_file_system_type)) != 0) {
		debug_log(DEBUG_ERROR, "ReadPen has not mounted to MT7628.\n");
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");
		cJSON_Error(json, Error_Mount, ret);
		goto end;
	}
	
	if (g_update_time) {
		gettimeofday(&g_tv, NULL);
		g_time_stop = g_tv.tv_sec*1000 + g_tv.tv_usec/1000;
		g_time3 = g_time_stop - g_time_start;
	}
	
	if (check_dir(param.dir, param.mount_point, 1) != 0) {
		debug_log(DEBUG_ERROR, "DIR Failed.\n");
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");
		cJSON_Error(json, Error_Dir);
		goto end;
	}
	
	if (g_update_time) {
		gettimeofday(&g_tv, NULL);
		g_time_stop = g_tv.tv_sec*1000 + g_tv.tv_usec/1000;
		g_time4 = g_time_stop - g_time_start;
	}
	
	//debug_log(DEBUG_TRACE, "%s %d f:%s m:%s d:%s\n", __FUNCTION__, __LINE__, param.filename, param.mount_point, param.dir);

	//执行命令 用户查询进度条 开启下载线程 下载
	//文件名已存在 无法下载
	
	if (pthread_mutex_trylock(&donwload_lock)) {
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");
		cJSON_Error(json, Error_DownloadIng);
		goto end;
	}

	delfile(param.filename, param.mount_point, param.dir);
	
	if (g_update_time) {
		gettimeofday(&g_tv, NULL);
		g_time_stop = g_tv.tv_sec*1000 + g_tv.tv_usec/1000;
		g_time5 = g_time_stop - g_time_start;
	}
	pthread_mutex_init(&is_donwloading_lock, NULL);
	download_status = 0;
	
	//开启 固件更新线程
	debug_log(DEBUG_TRACE, "Start Download Thread.\n");
	pthread_create(&download_tid, NULL, download_thread, &param);
	(void)pthread_detach(download_tid);
	pthread_cond_wait(&download_cond, &donwload_lock);


	#if 0
	if (download_start(url, g_mount_point, dir, filename, resId) != 0) {
		debug_log(DEBUG_ERROR, "download fail.\n");
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");
		cJSON_Error(json, Error_DownloadFail);
		if (pthread_mutex_trylock(&donwload_lock)) {
			debug_log(DEBUG_ERROR, "unlock download .\n");
			pthread_mutex_unlock(&donwload_lock);
		}
		goto end;
	}
	#endif
	
	if (g_update_time) {
		gettimeofday(&g_tv, NULL);
		g_time_stop = g_tv.tv_sec*1000 + g_tv.tv_usec/1000;
		g_time6 = g_time_stop - g_time_start;
	}
	
	cJSON_AddStringToObject(json, "msg", "OK");
	cJSON_AddStringToObject(json, "status", "true");

end:
	if (g_update_time) {
		cJSON_AddNumberToObject(json, "time1", g_time1);
		cJSON_AddNumberToObject(json, "time2", g_time2);
		cJSON_AddNumberToObject(json, "time3", g_time3);
		cJSON_AddNumberToObject(json, "time4", g_time4);
		cJSON_AddNumberToObject(json, "time5", g_time5);
		cJSON_AddNumberToObject(json, "time6", g_time6);
	}
	
	return;
}

#endif

void download_init(void)
{
	pthread_mutex_init(&donwload_lock, NULL);
	
	pthread_cond_init(&download_cond, NULL);
}

void processbar_CJSON_proc(int status, cJSON *json, unsigned long ratio)
{
	cJSON *result = cJSON_CreateObject();
	
	cJSON_AddStringToObject(json, "msg", "OK");
	cJSON_AddStringToObject(json, "status", "true");
	
	if (status) {
		cJSON_AddNumberToObject(result, "hasTask", 1);
		cJSON_AddStringToObject(result, "downLoadFile", info->filepath);
		cJSON_AddNumberToObject(result, "processBar", ratio);
		cJSON_AddNumberToObject(result, "resId", info->resId);
		
	} else {
		cJSON_AddNumberToObject(result, "hasTask", 0);
		cJSON_AddNumberToObject(result, "processBar", 0);
	}
	
	cJSON_AddItemToObject(json, "result", result);
}

/**********************************************************
函数名称：processbar_url_parse
函数功能：解析process_bar方法\			
函数入参：getbuf: http://10.10.10.254:10008/processbar?&flag=end
函数返回值：0 OK
			1 FAIL
			jquery 返回解析得到的jquery字符串
**********************************************************/
int processbar_url_parse(char *getbuf, char **jquery, char **http_header)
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
		*ptr = '\0';//截取jquery
	} else {
		debug_log(DEBUG_ERROR, "download callback str end not exist. \n");
		goto fail;
	}

	return 0;

fail:
	return -1;
}

void processbar_method(char *http_request, cJSON *json, char **jquery, char **http_header)
{
	int ret;
	unsigned long ratio;
	int query_ret = 0;
	
	ret = processbar_url_parse(http_request, jquery, http_header);
	if (ret < 0) {
		debug_log(DEBUG_ERROR, "Process Bar Method Failed.\n");
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");
		cJSON_Error(json, Error_ProcessBarMethod, jquery);
		goto end;
	}
	
	if (g_update_time) {
		gettimeofday(&g_tv, NULL);
		g_time_stop = g_tv.tv_sec*1000 + g_tv.tv_usec/1000;
		g_time2 = g_time_stop - g_time_start;
	}

	#if 0
	if ( (ret = download_query(&ratio)) != 0 ) {
		cJSON_AddStringToObject(json, "msg", "OK");
		if ( (Error_DownloadTimeout == ret) || (Error_DownloadProcessHasQuit == ret) ) {
			cJSON_AddStringToObject(json, "status", "fail");
			cJSON_Error(json, ret, jquery);
			memset(info, 0, sizeof(*info));
		} else {
			cJSON_AddStringToObject(json, "status", "true");
			processbar_CJSON_proc(0, json, 0);
		}

		pthread_mutex_unlock(&donwload_lock);
		
		goto end;;
	}
	#else 
	if (pthread_mutex_trylock(&donwload_lock)) {	//获取不到锁 说明正处于下载中
		if ( (query_ret = download_query(&ratio)) != 0 ) {
			debug_log(DEBUG_ERROR, "Download File Failed.\n");
			cJSON_AddStringToObject(json, "msg", "OK");
			cJSON_AddStringToObject(json, "status", "fail");
			cJSON_Error(json, query_ret);
		} else {
			processbar_CJSON_proc(1, json, ratio);
		}
		
		if ( (100 == ratio) || query_ret != 0) {
			free(info); info = NULL;
			pthread_mutex_unlock(&donwload_lock);
		}
		
	} else {
		processbar_CJSON_proc(0, json, ratio);
		pthread_mutex_unlock(&donwload_lock);
	}
	#endif
	
	if (g_update_time) {
		gettimeofday(&g_tv, NULL);
		g_time_stop = g_tv.tv_sec*1000 + g_tv.tv_usec/1000;
		g_time3 = g_time_stop - g_time_start;
	}

end:
	if (g_update_time) {
		cJSON_AddNumberToObject(json, "time1", g_time1);
		cJSON_AddNumberToObject(json, "time2", g_time2);
		cJSON_AddNumberToObject(json, "time3", g_time3);
	}
	
	
	return;
}

