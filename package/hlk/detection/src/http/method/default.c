#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <unistd.h>
#include <string.h>
#include <pthread.h>
#include <stdlib.h>     
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <errno.h>
#include<sys/types.h>

#include <sys/ioctl.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/prctl.h>
#include <sys/file.h>

#include "cJSON.h"
#include "led.h"
#include "http_server.h"
#include "common.h"

int default_url_parse(char *getbuf, char **jquery, char **http_header)
{
	char *ptr;
	
	if (ptr = strstr(getbuf, HTTP_HEADER_TOKEN)) {
		*http_header = ptr;
	} else {
		debug_log(DEBUG_ERROR, "GET HTTP HEADER token not exit.\n");
		goto fail;
	}

	debug_log(DEBUG_NOISE, "http_header:%s\n", *http_header);
	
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
	debug_log(DEBUG_NOISE, "jquery:%s\n", *jquery);
	
	return 0;
	
fail:
	return -1;

}

void default_method(char *http_request, cJSON *json, char **jquery, char **http_header)
{
	int ret;
	
	if( (ret = default_url_parse(http_request, jquery, http_header)) != 0) {
		cJSON_AddStringToObject(json, "msg", "Fail");
		return;
	}

	cJSON_AddStringToObject(json, "msg", "OK");
	cJSON_Error(json, Error_Unknown, jquery);

	return;
}

