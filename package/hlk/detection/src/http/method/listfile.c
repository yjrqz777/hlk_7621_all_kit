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
函数名称：list_file_parse
函数功能：解析listfile方法\			
函数入参：getbuf: http://10.10.10.254:10008/listfile?dst_dir=/media&flag=end
函数返回值：0 OK
			1 FAIL
			dir 返回解析得到的目录字符串
			jquery 返回解析得到的jquery字符串
**********************************************************/
static int listfile_url_parse(char *getbuf, char **dir, char **jquery, char **http_header)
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
	
	if (ptr = strstr(getbuf, DIR_TOKEN)) {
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
	
	return 0;
	
fail:
	return -1;
}

//http://192.168.163.130:10008/listfile?dst_dir=/media&flag=end
void listfile_method(char *http_request, cJSON *json, char **jquery, char **http_header)
{
	int ret;
	char *dir = NULL;

	ret = listfile_url_parse(http_request, &dir, jquery, http_header);
	if (ret < 0) {
		debug_log(DEBUG_ERROR, "Parse list Method Failed.\n");
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");
		
		cJSON_Error(json, Error_ListMethod, jquery);
		goto end;
	}
	
	if (g_update_time) {
		gettimeofday(&g_tv, NULL);
		g_time_stop = g_tv.tv_sec*1000 + g_tv.tv_usec/1000;
		g_time2 = g_time_stop - g_time_start;
	}

	#if 0
	debug_log(DEBUG_TRACE, "dir:\n%s\n", dir);
	debug_log(DEBUG_TRACE, "jquery:\n%s\n", *jquery);
	debug_log(DEBUG_TRACE, "http_header:\n%s\n", *http_header);
	#endif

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
		
	if (check_dir(dir, g_mount_point, 0) != 0) {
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
		
	cJSON_AddStringToObject(json, "msg", "OK");
	cJSON_AddStringToObject(json, "status", "true");
	
	fname_to_json(json, dir, g_mount_point);

end:
	if (g_update_time) {
		cJSON_AddNumberToObject(json, "time1", g_time1);
		cJSON_AddNumberToObject(json, "time2", g_time2);
		cJSON_AddNumberToObject(json, "time3", g_time3);
		cJSON_AddNumberToObject(json, "time4", g_time4);
	}

	return;
}

