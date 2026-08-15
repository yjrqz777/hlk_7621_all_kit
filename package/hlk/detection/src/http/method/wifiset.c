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
#include "hilink.h"

int wifiset(char *ssid, char *passwd, char *security, char *channel)
{
	//通知wifi_auto进程 发送ssid passwd security channel
	const char *fifo_name = WIFI_AUTO_FIFO;
	int pipe_fd = -1;
	int ret;
 	struct wifi_message msg;
	const int open_mode = O_WRONLY;

	if ( access(fifo_name, F_OK) == -1) {
		debug_log(DEBUG_TRACE, "Wifi Fifo Access Failed");
		return -1;
	}
	
	pipe_fd = open(fifo_name, open_mode);
	if (pipe_fd < 0) {
		debug_log(DEBUG_ERROR, "Open Wifi FiFo Fail");
		return -1;
	}

	if( (strstr(security, "none")) || (strstr(security, "NONE")) || (strstr(security, "OPEN")) ) {
		strcpy(msg.AutoMode, "OPEN");
		strcpy(msg.EncType, "NONE");
	} else if ((strstr(security, "WEP"))) {
		strcpy(msg.AutoMode, "SHARED");
		strcpy(msg.EncType, "WEP");
	} else if ((strstr(security,"WPA2"))) {
		if ((strstr(security,"TKIP"))) {
			
			strcpy(msg.AutoMode, "WPA2PSK");
			strcpy(msg.EncType, "TKIP");
		} else {
			strcpy(msg.AutoMode, "WPA2PSK");
			strcpy(msg.EncType, "AES");
		}
	} else if ((strstr(security,"WPA"))) {
		if ((strstr(security,"TKIP"))) {
			strcpy(msg.AutoMode, "WPAPSK");
			strcpy(msg.EncType, "TKIP");
		} else {
			strcpy(msg.AutoMode, "WPAPSK");
			strcpy(msg.EncType, "AES");
		}
	} else{
		strcpy(msg.AutoMode, "WPA2PSK");
		strcpy(msg.EncType, "AES");
	}

	strcpy(msg.ssid, ssid);
	strcpy(msg.passwd, passwd);
	strcpy(msg.Channel, channel);
	
	ret = write(pipe_fd, &msg, sizeof(struct wifi_message));
	if (ret != sizeof(struct wifi_message)) {
		debug_log(DEBUG_TRACE, "write  %d errno :%d %s\n", ret, errno, strerror(errno));
		ret = -1;
	} else {
		ret = 0;
	}
	
	debug_log(DEBUG_TRACE, "return %d\n", ret);
	
	close(pipe_fd);
	
	return ret;
}


/**********************************************************
函数名称：wifiset_url_parse
函数功能：解析wifi set方法
函数入参：getbuf: http://192.168.16.254:10008/WiFiSet?SSID=TP-LINK_6D85&Passwd=12345678&Security=WPAWPA2/PSK&Channel=1&flag=end&callback=_jsonp40c3j5q27gh
函数返回值：0 OK
			1 FAIL
			jquery 返回解析得到的jquery字符串
**********************************************************/
int wifiset_url_parse(char *getbuf, char **jquery, char**http_header, char **ssid, char **passwd, char **Security, char **Channel)
{
	char *ptr;
#define SSID_TOKEN "SSID="
#define PASSWD_TOKEN "Passwd="
#define SECURITY_TOKEN "Security="
#define CHANNEL_TOKEN "Channel="
	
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
	if (ptr = strstr(getbuf, CHANNEL_TOKEN)) {
		*Channel = ptr + strlen(CHANNEL_TOKEN);
	} else {
		debug_log(DEBUG_ERROR, "GET Wifi Channel token not exit.\n");
		goto fail;
	}
	
	if (ptr = strchr(*Channel, '&')) { //从左向右找& 找到&后改为'\0'
		*ptr = '\0';//截取ssid字符串
	} else {
		debug_log(DEBUG_ERROR, "WifiSet Channel end mark not exist. \n");
		goto fail;
	}
	
	if (ptr = strstr(getbuf, SECURITY_TOKEN)) {
		*Security = ptr + strlen(SECURITY_TOKEN);
	} else {
		debug_log(DEBUG_ERROR, "GET Wifi Security token not exit.\n");
		goto fail;
	}
	
	if (ptr = strchr(*Security, '&')) { //从左向右找& 找到&后改为'\0'
		*ptr = '\0';//截取ssid字符串
	} else {
		debug_log(DEBUG_ERROR, "WifiSet Security end mark not exist. \n");
		goto fail;
	}
	
	if (ptr = strstr(getbuf, PASSWD_TOKEN)) {
		*passwd = ptr + strlen(PASSWD_TOKEN);
	} else {
		debug_log(DEBUG_ERROR, "GET Wifi Passwd token not exit.\n");
		goto fail;
	}
	
	if (ptr = strchr(*passwd, '&')) { //从左向右找& 找到&后改为'\0'
		*ptr = '\0';//截取ssid字符串
	} else {
		debug_log(DEBUG_ERROR, "WifiSet Passwd end mark not exist. \n");
		goto fail;
	}

	if (ptr = strstr(getbuf, SSID_TOKEN)) {
		*ssid = ptr + strlen(SSID_TOKEN);
	} else {
		debug_log(DEBUG_ERROR, "GET Wifi SSID token not exit.\n");
		goto fail;
	}
	
	if (ptr = strchr(*ssid, '&')) { //从左向右找& 找到&后改为'\0'
		*ptr = '\0';//截取ssid字符串
	} else {
		debug_log(DEBUG_ERROR, "WifiSet ssid end mark not exist. \n");
		goto fail;
	}
		
	return 0;
fail:
	return -1;

}


void wifiset_method(char *http_request, cJSON *json, char **jquery, char **http_header)
{
	int ret;
	char *ssid = NULL, *passwd = NULL, *security = NULL, *channel = NULL;
	
	//http://192.168.16.254:10008/WiFiSet?SSID=TP-LINK_6D85&Passwd=12345678&flag=end
	ret = wifiset_url_parse(http_request, jquery, http_header, &ssid, &passwd, &security, &channel);
	if (ret < 0) {
		debug_log(DEBUG_ERROR, "WiFiSet Method Failed.\n");
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");
		cJSON_Error(json, Error_WiFiSetMethod, jquery);
		return;
	}
	
	debug_log(DEBUG_TRACE, "jquery:\n%s\n", *jquery);
	debug_log(DEBUG_TRACE, "http_header:\n%s\n", *http_header);
	debug_log(DEBUG_TRACE, "ssid:\n%s\n", ssid);
	debug_log(DEBUG_TRACE, "passwd:\n%s\n", passwd);
	debug_log(DEBUG_TRACE, "Security:\n%s\n", security);
	debug_log(DEBUG_TRACE, "Channel:\n%s\n", channel);


	//通知wifi_auto进程去配置 可能比较合适
	ret = wifiset(ssid , passwd, security, channel);
	if (ret < 0) {
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");
		cJSON_Error(json, Error_WiFiSet, jquery);
		return;
	}
	
	cJSON_AddStringToObject(json, "msg", "OK");
	cJSON_AddStringToObject(json, "status", "true");

	return;
}

