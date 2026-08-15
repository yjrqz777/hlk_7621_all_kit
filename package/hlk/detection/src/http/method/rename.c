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

int changename(char *filepath, char *mount_point, char *change)
{
	FILE *fp = NULL;
	char oldpath[256], newpath[256];
	int rc;
	char *ptr;
	
	//拼接文件路径
	strcpy(oldpath, mount_point);
	strcat(oldpath, "/");
	strcat(oldpath, filepath);

	fp = fopen(oldpath, "rb");
	if (NULL == fp) {
		debug_log(DEBUG_ERROR, "Open file %s failed !!!\n", oldpath);
		return -1;
	}

	fclose(fp);

	strcpy(newpath, oldpath);

	ptr = strrchr(newpath, '/');

	strcpy(ptr+1, change);
	
	debug_log(DEBUG_INFO, "new path:%s old path:%s\n", newpath, oldpath);

	rc = rename(oldpath, newpath);
	if (rc) {
		debug_log(DEBUG_ERROR, "rename faile %s\n", strerror(errno));
		return -1;
	}

	do_system("sync");

	if (access(newpath, R_OK) != 0) {
		debug_log(DEBUG_ERROR, "access NewPath %s not exist", newpath);
		return -1;
	}

	if (access(oldpath, R_OK) == 0) {
		debug_log(DEBUG_ERROR, "access OldPath is exist", oldpath);
		return -1;
	}

	return 0;
}


/**********************************************************
函数名称：rename_url_parse
函数功能：解析rename_parse方法\			
函数入参：getbuf: http://10.10.10.254:10008/rename?filename=/media/luke.txt&changedname=/media/luke123.bk&flag=end
函数返回值：0 OK
			1 FAIL
			filename 返回解析得到的文件路径
			changedname 返回解析得到的修改文件路径
			jquery 返回解析得到的jquery字符串
**********************************************************/
static int rename_url_parse(char *getbuf, char **filename, char **change, char **jquery, char**http_header)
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
		debug_log(DEBUG_ERROR, "rename filename not exist.\n");
		goto fail;
	}
	
	if (ptr = strchr(*filename, '&')) { //从左向右找& 找到&后改为'\0'
		*ptr = '\0';//截取filename字符串
	} else {
		debug_log(DEBUG_ERROR, "rename filename end mark not exist. \n");
		goto fail;
	}

	if (ptr = strstr(*filename+strlen(*filename)+1, CHANGENAME_TOKEN)) {
		*change = ptr + strlen(CHANGENAME_TOKEN);
	} else {
		debug_log(DEBUG_ERROR, "rename change name path not exit.\n");
		goto fail;
	}
	
	if (ptr = strchr(*change, '&')) {	//从左向右找& 找到&后改为'\0'
		*ptr = '\0';//截取changename字符串
	} else {
		debug_log(DEBUG_ERROR, "rename change name path end mark not exist. \n");
		goto fail;
	}


	
	return 0;
fail:
	return -1;

}

void rename_method(char *http_request, cJSON *json, char **jquery, char **http_header)
{
	int ret;
	char *dir = NULL;
	char *filename = NULL;
	char *change = NULL;
	//rename
	//http://10.10.10.254:10008/rename?filename=/media/luke.txt&changedname=/media/luke123.bk&flag=end

	ret = rename_url_parse(http_request, &filename, &change, jquery, http_header);
	if (ret < 0) {
		debug_log(DEBUG_ERROR, "ChangeNameS Method Failed.\n");
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");
		cJSON_Error(json, Error_RenameMthod, jquery);
		goto end;
	}
	if (g_update_time) {
		gettimeofday(&g_tv, NULL);
		g_time_stop = g_tv.tv_sec*1000 + g_tv.tv_usec/1000;
		g_time2 = g_time_stop - g_time_start;
	}

	debug_log(DEBUG_TRACE, "filename:\n%s\n", filename);
	debug_log(DEBUG_TRACE, "changename:\n%s\n", change);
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

	if (changename(filename, g_mount_point, change) ) {
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");
		cJSON_Error(json, Error_FileNotExist);
		goto end;
	}
	if (g_update_time) {
		gettimeofday(&g_tv, NULL);
		g_time_stop = g_tv.tv_sec*1000 + g_tv.tv_usec/1000;
		g_time4 = g_time_stop - g_time_start;
	}

	cJSON_AddStringToObject(json, "msg", "OK");
	cJSON_AddStringToObject(json, "status", "true");

end:
	if (g_update_time) {
		cJSON_AddNumberToObject(json, "time1", g_time1);
		cJSON_AddNumberToObject(json, "time2", g_time2);
		cJSON_AddNumberToObject(json, "time3", g_time3);
		cJSON_AddNumberToObject(json, "time4", g_time4);
	}

	return;
}
