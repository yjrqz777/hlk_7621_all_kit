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

int readblock(char *filepath, char *mount_point, unsigned long int offset, unsigned long int length, char *read_result)
{	
	FILE *fp = NULL;
	long f_len;
	unsigned char *data = NULL;
	int i = 0;	
	char realpathp[256];
	
	//拼接文件路径
	strcpy(realpathp, mount_point);
	strcat(realpathp, "/");
	strcat(realpathp, filepath);

	fp = fopen(realpathp, "rb");
	if (NULL == fp) {
		debug_log(DEBUG_ERROR, "Open file %s failed get file path:%s !!!\n", realpathp, filepath);
		return -1;
	}

	fseek(fp, 0, SEEK_END);
	
	f_len = ftell(fp);
		
	if (f_len < offset) {
		debug_log(DEBUG_ERROR, "offset is invalid!!!\n");
		fclose(fp);
		return -1;
	}

	if (offset + length > f_len) {
		debug_log(DEBUG_ERROR, "length is invalid.\n");
		fclose(fp);
		return -1;
	}
	
	data = (unsigned char *)malloc(length);
	if (NULL == data) {
		debug_log(DEBUG_ERROR, "malloc failed length:%ld \n", length);
		fclose(fp);
		return -1;
	}
	
	fseek(fp, offset, SEEK_SET);
	
	//debug_log(DEBUG_INFO, "datasize : %ld\n", length);

	#if 1
	(void)fread(data, length, 1, fp);
	#else
	//改为超时 否则会卡住
	fread_timeout(data, length, 1, fp, 10);
	#endif
		
	for(i = 0; i < length; i++) {
		sprintf(&(read_result[i*2]), "%02x", data[i]);
	}
	
	fclose(fp);
	free(data);

	return 0;
}


/**********************************************************
函数名称：readblock_url_parse
函数功能：解析read_block方法\			
函数入参：getbuf: http://10.10.10.254:10008/readblock?filename=/DICT/000.dab&org_offset=99&len=20&flag=end
函数返回值：0 OK
			1 FAIL
			dir 返回解析得到的目录字符串
			jquery 返回解析得到的jquery字符串
**********************************************************/
int readblock_url_parse(char *getbuf, char **filename, char **offset, char **length, char **jquery, char **http_header)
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
		debug_log(DEBUG_ERROR, "download dir not exit.\n");
		goto fail;
	}
	
	if (ptr = strchr(*filename, '&')) {	//从左向右找& 找到&后改为'\0'
		*ptr = '\0';//截取filename字符串
	} else {
		debug_log(DEBUG_ERROR, "readblock filename not exist. \n");
		goto fail;
	}

	if (ptr = strstr(*filename+strlen(*filename)+1, OFFSET_TOKEN)) {
		*offset = ptr + strlen(OFFSET_TOKEN);
	} else {
		debug_log(DEBUG_ERROR, "readblock offset not exit.\n");
		goto fail;
	}
	
	if (ptr = strchr(*offset, '&')) {	//从左向右找& 找到&后改为'\0'
		*ptr = '\0';//截取offset字符串
	} else {
		debug_log(DEBUG_ERROR, "download dir str end not exist. \n");
		goto fail;
	}

	if (ptr = strstr(*offset+strlen(*offset)+1, BLOCK_LEN_TOKEN)) {
		*length = ptr + strlen(BLOCK_LEN_TOKEN);
	} else {
		debug_log(DEBUG_ERROR, "readblock offset not exit.\n");
		goto fail;
	}
	
	if (ptr = strchr(*length, '&')) {	//从左向右找& 找到&后改为'\0'
		*ptr = '\0';//截取offset字符串
	} else {
		debug_log(DEBUG_ERROR, "download dir str end not exist. \n");
		goto fail;
	}
	
	return 0;
	
fail:
	return -1;
}

void readblock_method(char *http_request, cJSON *json, char **jquery, char **http_header)
{
	int ret;
	char *dir = NULL;
	char *filename = NULL, *offset_str = NULL, *length_str = NULL;
	char *endptr;
	struct timeval tv;
	long offset, length;
	char *read_result = NULL;

	//read block and change data to ASCII string
	//http://192.168.163.130:10008/readblock?filename=/DICT/000.dab&org_offset=99&len=20&flag=end
	
	ret = readblock_url_parse(http_request, &filename, &offset_str, &length_str, jquery, http_header);
	if (ret < 0) {
		debug_log(DEBUG_ERROR, "Parse readblock Method Failed.\n");
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");
		cJSON_Error(json, Error_ReadBlockMethod, jquery);
		goto end;
	}
	
	if (g_update_time) {
		gettimeofday(&g_tv, NULL);
		g_time_stop = g_tv.tv_sec*1000 + g_tv.tv_usec/1000;
		g_time2 = g_time_stop - g_time_start;
	}

	#if 0
	debug_log(DEBUG_TRACE, "filename:\n%s\n", filename);
	debug_log(DEBUG_TRACE, "offset:\n%s\n", offset_str);
	debug_log(DEBUG_TRACE, "length:\n%s\n", length_str);
	debug_log(DEBUG_TRACE, "jquery:\n%s\n", *jquery);
	debug_log(DEBUG_TRACE, "http_header:\n%s\n", *http_header);
	#endif

	if ( (ret = CheckReadPen(g_mount_point, g_file_system_type)) != 0 ) {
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
	
	length = strtol(length_str, &endptr, 10);
	if (length == LONG_MIN || length == LONG_MAX || (NULL != endptr && endptr != length_str+strlen(length_str))) {
		debug_log(DEBUG_ERROR, "str to long failed length:%p endptr:%p length:%ld\n", length_str, endptr, length);
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");						
		cJSON_Error(json, Error_Length);
		goto end;
	}
	
	offset = strtol(offset_str, &endptr, 10);
	if (offset == LONG_MIN || offset == LONG_MAX || (NULL != endptr && endptr != offset_str+strlen(offset_str))) {
		debug_log(DEBUG_ERROR, "str to long failed length:%p endptr:%p offset:%ld\n", length_str, endptr, offset);
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");
		cJSON_Error(json, Error_Offset);
		goto end;
	}

	read_result = (char *)malloc(length * 2 + 1);
	memset(read_result, 0, length * 2 + 1);
	
	if (readblock(filename, g_mount_point, offset, length, read_result) ) {
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");
		cJSON_Error(json, Error_ReadBlock);
		free(read_result);
		goto end;
	}
	
	if (g_update_time) {
		gettimeofday(&g_tv, NULL);
		g_time_stop = g_tv.tv_sec*1000 + g_tv.tv_usec/1000;
		g_time4 = g_time_stop - g_time_start;
	}
	
	cJSON_AddStringToObject(json, "msg", "OK");
	cJSON_AddStringToObject(json, "status", "true");
	
	cJSON_AddStringToObject(json, "result", read_result);

end:
	if (g_update_time) {
		cJSON_AddNumberToObject(json, "time1", g_time1);
		cJSON_AddNumberToObject(json, "time2", g_time2);
		cJSON_AddNumberToObject(json, "time3", g_time3);
		cJSON_AddNumberToObject(json, "time4", g_time4);
	}
	
	free(read_result);

	return;
}


