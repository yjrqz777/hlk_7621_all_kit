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
函数功能：解析getversion_url_parse方法\			
函数入参：getbuf: http://10.10.10.254:10008/getversion_url_parse&flag=end
函数返回值：0 OK
			1 FAIL
			jquery 返回解析得到的jquery字符串
**********************************************************/
int getversion_url_parse(char *getbuf, char **newVersion, char **jquery, char **http_header)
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
		debug_log(DEBUG_ERROR, "getversion callback str end not exist. \n");
		goto fail;
	}
	
	if (ptr = strstr(getbuf, NEW_VERSION_TOKEN)) {
		*newVersion = ptr + strlen(NEW_VERSION_TOKEN);
	} else {
		debug_log(DEBUG_ERROR, "getversion newversion not exit.\n");
		goto fail;
	}
	
	if (ptr = strchr(*newVersion, '&')) {	//从左向右找& 找到&后改为'\0'
		*ptr = '\0';//截取需要下载的url
	} else {
		debug_log(DEBUG_ERROR, "download dir str end not exist. \n");
		goto fail;
	}

	return 0;
	
fail:
	return -1;

}

#ifdef CONFIG_FACTORY_FIRMWARE
#define VERSION_FILE "/proc/version"
#elif CONFIG_OPENWRT
#define VERSION_FILE "/etc/openwrt_release"
#elif CONFIG_TRANSPARENT
#define VERSION_FILE "/proc/version"
#endif

int getversion(char *version, char *newversion)
{
	FILE *fp;
	char *ptr_version, *ptr, *tmp_ptr;
	char buf[256];
	long cur_ver = 0, new_ver = 0;
	char *end = NULL;

	fp = fopen(VERSION_FILE, "r");

#ifdef CONFIG_FACTORY_FIRMWARE
	ptr = fgets(buf, 256, fp);
	ptr = strstr(buf, FIRMWARE_START);
#elif CONFIG_OPENWRT
	do {
		ptr = fgets(buf, 256, fp);
		if ( (ptr_version = strstr(ptr, "DISTRIB_DESCRIPTION=")) != NULL) {
			ptr = ptr_version+sizeof("DISTRIB_DESCRIPTION=");
			syslog(LOG_DEBUG, "DISTRIB_DESCRIPTION:%s", ptr_version);
			syslog(LOG_DEBUG, "VERSION:%s", ptr);
			tmp_ptr = strrchr(ptr, '"');
			if (tmp_ptr != NULL)
				*tmp_ptr = '\0';
			syslog(LOG_DEBUG, "After VERSION:%s", ptr);
			break;
		}
	} while (ptr != NULL);
#elif CONFIG_TRANSPARENT
#endif
	strcpy(version, ptr);
#ifdef CONFIG_FACTORY_FIRMWARE
	version[strlen(version)-1] = '\0';
#endif

	fclose(fp);

	return 0;
}

//http://192.168.16.254:10008/getVersion?old_version=HLKMAYAZHINENG004&flag=end&callback=_jsonpen706tohwp4
void getversion_method(char *http_request, cJSON *json, char **jquery, char **http_header)
{
	int ret;
	char version[32] = {0};
	char *newVersion = NULL;
	
	//getdeviceid 获取点读笔ID USB
	ret = getversion_url_parse(http_request, &newVersion, jquery, http_header);
	if (ret < 0) {
		debug_log(DEBUG_ERROR, "GetVersion Method Failed.\n");
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");
		cJSON_Error(json, Error_GetVersionMethod, jquery);
		return;
	}

	#if 0
	debug_log(DEBUG_TRACE, "jquery:\n%s\n", *jquery);
	debug_log(DEBUG_TRACE, "old version:\n%s\n", newVersion);
	debug_log(DEBUG_TRACE, "http_header:\n%s\n", *http_header);
	#endif

	if (strstr(newVersion, FIRMWARE_START) == NULL) {	//判断url中的版本号是否符合要求
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");
		cJSON_Error(json, Error_GetVersionNewVersionError, jquery);
		goto end;
	}
	
	cJSON_AddStringToObject(json, "msg", "OK");
	cJSON_AddStringToObject(json, "status", "true");
	

	ret = getversion(version, newVersion);

	
	cJSON *result = cJSON_CreateObject();
	cJSON_AddStringToObject(result, "version", version);
	
	if (ret) {
		cJSON_AddStringToObject(result, "update", "true");
	} else {
		cJSON_AddStringToObject(result, "update", "false");
	}
	
	cJSON_AddItemToObject(json, "result", result);
end:
	
	if (g_update_time) {
		cJSON_AddNumberToObject(json, "time1", g_time1);
	}

	return;
}

