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

static int wifiscan(cJSON *json)
{
	FILE *pp;
	char cmd[256], *ptr;
	char channel[4], ssid[186], bssid[20], security[23];
	char signal[9], mode[7], ext_ch[7], net_type[3];
	int i, space_start;
	
	struct cJSON_obj_info *cJSON_info, *n;
	cJSON *Array = cJSON_CreateArray();

	int j = 0;	
	int ret = 0;
	
	system("iwpriv ra0 set SiteSurvey=1");
	
	sleep(1); // for get the SCAN result. (2G + 5G may enough for 5 seconds)
	
	sprintf(cmd, "iwpriv ra0 get_site_survey");
	if ( !(pp = popen(cmd, "r")) ) {
		debug_log(DEBUG_ERROR, "execute get_site_survey fail!");
		return -1;
	}

	memset(cmd, 0, sizeof(cmd));
	fgets(cmd, sizeof(cmd), pp);	//前两行非数据
	fgets(cmd, sizeof(cmd), pp);
	debug_log(DEBUG_DEBUG, "WiFi Scan Result.\n");
	
	while (fgets(cmd, sizeof(cmd), pp)) {
		if (strlen(cmd) < 4)
			break;
		
		ptr = cmd;

		//"%-4s%-50s%-20s%-23s%-9s%-7s%-7s%-3s\n" 原始数据在 cmm_info.c RTMPIoctlGetSiteSurvey       函数中填充填充
		//"Ch", "SSID", "BSSID", "Security", "Siganl(%)", "W-Mode", " ExtCH"," NT"
		
		sscanf(ptr, "%4s%50s%20s%23s%9s%7s%7s%3s\n", channel, ssid, bssid, security, signal, mode, ext_ch, net_type);

		debug_log(DEBUG_TRACE, "%s %s %s %s %s %s %s", channel, ssid, bssid, security, signal, mode, ext_ch, net_type);
		
		cJSON_info = malloc(sizeof(*cJSON_info));
		memset(cJSON_info, 0, sizeof(*cJSON_info));
		cJSON_info->obj = cJSON_CreateObject();
		
		cJSON_AddStringToObject(cJSON_info->obj, "Ch", channel);
		if (strcmp(ssid, "nilnillnilllnillllnilllllnil") == 0) {
			//隐藏wifi
			cJSON_AddStringToObject(cJSON_info->obj, "SSID", "");
		} else {
			cJSON_AddStringToObject(cJSON_info->obj, "SSID", ssid);
		}
		cJSON_AddStringToObject(cJSON_info->obj, "BSSID", bssid);
		cJSON_AddStringToObject(cJSON_info->obj, "Security", security);
		cJSON_AddStringToObject(cJSON_info->obj, "Signal(%)", signal);
		cJSON_AddStringToObject(cJSON_info->obj, "W-Moe", mode);
		cJSON_AddStringToObject(cJSON_info->obj, "ExtCh", ext_ch);
		cJSON_AddStringToObject(cJSON_info->obj, "NT", ext_ch);
		
		list_add(&cJSON_info->next, &cJSON_wifiscan_list);
	}
	
	list_for_each_entry_safe(cJSON_info, n, &cJSON_wifiscan_list, next) {
		cJSON_AddItemToArray(Array, cJSON_info->obj);
		list_del(&cJSON_info->next);
	}
	
	cJSON_AddItemToObject(json, "result", Array);
	
	pclose(pp);

	return 0;
}

/**********************************************************
函数名称：wifiscan_url_parse
函数功能：解析wifiscan方法
函数入参：getbuf: http://192.168.16.254:10008/WiFiScan?flag=end&callback=_jsonp40c3j5q27gh
函数返回值：0 OK
			1 FAIL
			jquery 返回解析得到的jquery字符串
**********************************************************/
static int wifiscan_url_parse(char *getbuf, char **jquery, char**http_header)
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
		debug_log(DEBUG_ERROR, "WiFiScan callback str end not exist. \n");
		goto fail;
	}
		
	return 0;
fail:
	return -1;

}

void wifiscan_method(char *http_request, cJSON *json, char **jquery, char **http_header)
{
	int ret;
	
	//扫描wifi 返回wifi扫描结果
	//http://192.168.16.254:10008/WiFiScan?flag=end
	ret = wifiscan_url_parse(http_request, jquery, http_header);
	if (ret < 0) {
		debug_log(DEBUG_ERROR, "WiFiScan Method Failed.\n");
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");
		cJSON_Error(json, Error_WiFiScanMethod, jquery);
		return;
	}
	debug_log(DEBUG_TRACE, "jquery:\n%s\n", *jquery);
	debug_log(DEBUG_TRACE, "http_header:\n%s\n", *http_header);

	ret = wifiscan(json);
	if (ret < 0) {
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");
		cJSON_Error(json, Error_WiFiScan, jquery);
		return;
	}
	cJSON_AddStringToObject(json, "msg", "OK");
	cJSON_AddStringToObject(json, "status", "true");

	return;
}

