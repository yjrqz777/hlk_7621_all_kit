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

void remove_special_char(char *str)
{
	char *p;
	char *pp;
	p = str;

	while ( (' '== *p)|| ('\t' == *p) || ('\n' == *p) || ('\r' == *p)) {
		p++;
	}
	
	while ( (pp = strrchr(p, ' ')) != NULL ) {
		*pp = '\0';
	}

	while ( (pp = strrchr(p, '\t')) != NULL ) {
		*pp = '\0';
	}

	while ( (pp = strrchr(p, '\n')) != NULL ) {
		*pp = '\0';
	}
	
	while ( (pp = strrchr(p, '\r')) != NULL ) {
		*pp = '\0';
	}

	strcpy(str, p);
	
}


/**********************************************************
函数名称：getdeviceid_url_parse
函数功能：解析getdeviceid_url_parse方法\			
函数入参：getbuf: http://10.10.10.254:10008/readpenid&flag=end
函数返回值：0 OK
			1 FAIL
			jquery 返回解析得到的jquery字符串
**********************************************************/
int getdeviceid_url_parse(char *getbuf, char **jquery, char **http_header)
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

int getdeviceid(char *vendor, char *model, char *rev)
{
	FILE *fp;
	char buf[256];
	char *ptr_vendor, *ptr_model, *ptr_rev, *ptr;
#define VENDOR_TOKEN "Vendor:"
#define MODEL_TOKEN "Model:"
#define REV_TOKEN "Rev:"

	fp = fopen("/proc/scsi/scsi", "r");

	while (1) { 
		ptr = fgets(buf, 256, fp);
		if (NULL == ptr) {
			break;
		}
		if ( strstr(buf, "Vendor:") != NULL) {
			//Vendor: maiya    Model: 907              Rev: 2.14
			ptr_vendor = strstr(buf, VENDOR_TOKEN);
			ptr_model = strstr(buf, MODEL_TOKEN);
			ptr_rev = strstr(buf, REV_TOKEN);
			memcpy(vendor, ptr_vendor+strlen(VENDOR_TOKEN), ptr_model-ptr_vendor-strlen(VENDOR_TOKEN));
			memcpy(model, ptr_model+strlen(MODEL_TOKEN), ptr_rev-ptr_model-strlen(MODEL_TOKEN));
			memcpy(rev, ptr_rev+strlen(REV_TOKEN), buf+strlen(buf)-ptr_rev-strlen(REV_TOKEN));

			remove_special_char(vendor);
			remove_special_char(model);
			remove_special_char(rev);
			
			break;
		}
	}

	fclose(fp);

	if (ptr)
		return 0;
	
	return -1;
}

void getdeviceid_method(char *http_request, cJSON *json, char **jquery, char **http_header)
{
	int ret;	
	char vendor[32] = {0};
	char model[32] = {0};
	char rev[32] = {0};
	
	//getdeviceid 获取点读笔ID USB
	ret = getdeviceid_url_parse(http_request, jquery, http_header);
	if (ret < 0) {
		debug_log(DEBUG_ERROR, "GetDeviceid Method Failed.\n");
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");
		cJSON_Error(json, Error_GetDeviceIdMethod, jquery);
		goto end;
	}

	#if 0
	debug_log(DEBUG_TRACE, "jquery:\n%s\n", *jquery);
	debug_log(DEBUG_TRACE, "http_header:\n%s\n", *http_header);
	#endif

	if (getdeviceid(vendor, model, rev)) {
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");
		cJSON_Error(json, Error_DeviceNotFound);
		goto end;
	}
	
	cJSON_AddStringToObject(json, "msg", "OK");
	cJSON_AddStringToObject(json, "status", "true");

	cJSON *result = cJSON_CreateObject();

	cJSON_AddStringToObject(result, "vendor", vendor);
	cJSON_AddStringToObject(result, "model", model);
	cJSON_AddStringToObject(result, "rev", rev);
		
	cJSON_AddItemToObject(json, "result", result);

end:	
	if (g_update_time) {
		cJSON_AddNumberToObject(json, "time1", g_time1);
	}

	return;
}

