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
函数名称：reboot_url_parse
函数功能：解析wifiscan方法
函数入参：getbuf: http://192.168.16.254:10008/reboot?flag=end&callback=_jsonp40c3j5q27gh
函数返回值：0 OK
			1 FAIL
			jquery 返回解析得到的jquery字符串
**********************************************************/
static int reboot_url_parse(char *getbuf, char **jquery, char**http_header)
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
		debug_log(DEBUG_ERROR, "reboot callback str end not exist. \n");
		goto fail;
	}
		
	return 0;
fail:
	return -1;

}

void reboot_CJSON_proc(cJSON *json, int update)
{
	cJSON *result = cJSON_CreateObject();
	
	cJSON_AddStringToObject(json, "msg", "OK");
	cJSON_AddStringToObject(json, "status", "true");
	
	if (update) {
		cJSON_AddStringToObject(result, "reboot", "true");
		http_run = 0;
		
	} else {
		cJSON_AddStringToObject(result, "reboot", "false");
	}
	
	cJSON_AddItemToObject(json, "result", result);
}


void reboot_method(char *http_request, cJSON *json, char **jquery, char **http_header)
{
	int ret;
	
	//扫描wifi 返回wifi扫描结果
	//http://192.168.16.254:10008/WiFiScan?flag=end
	ret = reboot_url_parse(http_request, jquery, http_header);
	if (ret < 0) {
		debug_log(DEBUG_ERROR, "Reboot Method Failed.\n");
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");
		cJSON_Error(json, Error_RebootMethod, jquery);
		return;
	}
	
	debug_log(DEBUG_TRACE, "jquery:\n%s\n", *jquery);
	debug_log(DEBUG_TRACE, "http_header:\n%s\n", *http_header);

	if (g_update_info != NULL) {
		reboot_CJSON_proc(json, 0);
	} else {
		reboot_CJSON_proc(json, 1);
	}

	return;
}


