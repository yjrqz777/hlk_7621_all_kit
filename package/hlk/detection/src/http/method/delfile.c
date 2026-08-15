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

#include "cJSON.h"
#include "led.h"

#include "common.h"
#include "http_server.h"

/**********************************************************
函数名称：delfile_url_parse
函数功能：解析delete_parse方法\			
函数入参：getbuf: http://192.168.16.254:10008/rename?filename=/media/luke.txt&flag=end
函数返回值：0 OK
			1 FAIL
			filename 返回解析得到的文件路径
			jquery 返回解析得到的jquery字符串
**********************************************************/
int delfile_url_parse(char *getbuf, char **filename, char **jquery, char**http_header)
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
	
	if (ptr = strstr(getbuf, FILENAME_TOKEN)) {
		*filename = ptr + strlen(FILENAME_TOKEN);
	} else {
		debug_log(DEBUG_ERROR, "delete filename not exist.\n");
		goto fail;
	}
	
	if (ptr = strchr(*filename, '&')) { //从左向右找& 找到&后改为'\0'
		*ptr = '\0';//截取filename字符串
	} else {
		debug_log(DEBUG_ERROR, "rename filename end mark not exist. \n");
		goto fail;
	}
	
	return 0;
fail:
	return -1;

}

int delfile(char *filename, char *mount_point, char *dir)
{
	int fd;
	int ret = -1;
	
	char realpathp[256];
	
	//拼接目录路径
	//strcpy(realpathp, USB_MOUNT_PATH);	//使用动态获取的路径 
	strcpy(realpathp, mount_point);
	strcat(realpathp, "/");
	strcat(realpathp, dir);
	strcat(realpathp, "/");
	strcat(realpathp, filename);
	debug_log(DEBUG_INFO, "----------------check %s has exist.-----------------\n", realpathp);

	fd = open(realpathp, O_RDONLY);
	if (fd > 0) {
		debug_log(DEBUG_TRACE, "%s is exist.\n", realpathp);
		close(fd);
		ret = unlink(realpathp);
		debug_log(DEBUG_TRACE, "unlink %s\n", realpathp);
	}
	
	strcat(realpathp, ".tmp"); 
	fd = open(realpathp, O_RDONLY);
	if (fd > 0) {
		debug_log(DEBUG_TRACE, "%s is exist.\n", realpathp);
		close(fd);
		ret = unlink(realpathp);
		debug_log(DEBUG_TRACE, "unlink %s\n", realpathp);
	}

	do_system("sync");

	return ret;
}

//http://192.168.16.254:10008/delFile?filename=/media/luke.txt&flag=end
void delfile_method(char *http_request, cJSON *json, char **jquery, char **http_header)
{
	int ret;
	char *filename = NULL;
	
	ret = delfile_url_parse(http_request, &filename, jquery, http_header);
	if (ret < 0) {
		debug_log(DEBUG_ERROR, "DeleteFile Method Failed.\n");
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");
		cJSON_Error(json, Error_DELMthod, jquery);
		return;
	}
	if (g_update_time) {
		gettimeofday(&g_tv, NULL);
		g_time_stop = g_tv.tv_sec*1000 + g_tv.tv_usec/1000;
		g_time2 = g_time_stop - g_time_start;
	}
	
	debug_log(DEBUG_TRACE, "filename:\n%s\n", filename);
	debug_log(DEBUG_TRACE, "jquery:\n%s\n", *jquery);
	debug_log(DEBUG_TRACE, "http_header:\n%s\n", *http_header);
	
	if ( (ret = CheckReadPen(g_mount_point, g_file_system_type)) != 0) {
		debug_log(DEBUG_ERROR, "DeleteFile has not mounted to MT7628.\n");
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");
		cJSON_Error(json, Error_Mount, ret);
		return;
	}
	if (g_update_time) {
		gettimeofday(&g_tv, NULL);
		g_time_stop = g_tv.tv_sec*1000 + g_tv.tv_usec/1000;
		g_time3 = g_time_stop - g_time_start;
	}
	
	if (delfile(filename, g_mount_point, "/") ) {
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");
		cJSON_Error(json, Error_FileNotExist);
		return;
	}
	if (g_update_time) {
		gettimeofday(&g_tv, NULL);
		g_time_stop = g_tv.tv_sec*1000 + g_tv.tv_usec/1000;
		g_time4 = g_time_stop - g_time_start;
	}

	cJSON_AddStringToObject(json, "msg", "OK");
	cJSON_AddStringToObject(json, "status", "true");

	
	if (g_update_time) {
		cJSON_AddNumberToObject(json, "time1", g_time1);
		cJSON_AddNumberToObject(json, "time2", g_time2);
		cJSON_AddNumberToObject(json, "time3", g_time3);
		cJSON_AddNumberToObject(json, "time4", g_time4);
	}

	return;
}

