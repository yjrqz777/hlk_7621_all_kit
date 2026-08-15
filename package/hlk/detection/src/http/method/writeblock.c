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

int writeblock(char *filepath, char *mount_point, unsigned long int offset, unsigned long int length, char *write_data)
{
	FILE *fp = NULL;
	long f_len;
	unsigned char data[3] = {0};
	int i = 0;	
	char realpathp[256];
	long int x;
	char *endptr;
	unsigned char w;
	int rc;
	int fd;
	
	//拼接文件路径
	strcpy(realpathp, mount_point);
	strcat(realpathp, "/");
	strcat(realpathp, filepath);

	fp = fopen(realpathp, "rb+");
	if (NULL == fp) {
		debug_log(DEBUG_ERROR, "Open file %s failed !!!\n", realpathp);
		return -1;
	}

	rc = fseek(fp, offset, SEEK_SET);
	if (-1 == rc) {
		fclose(fp);
		return -1;
	}

	debug_log(DEBUG_NOISE, "start writing. fseek:%d\n", rc);
	for (i = 0; i < length*2; i+=2) {
		memcpy(data, &write_data[i], 2);
		x = strtol(data, &endptr, 16);
		w = (char)x;
		rc = fwrite(&w, 1, 1, fp);
		if (rc != 1) {
			fclose(fp);
			return -1;
		}
		debug_log(DEBUG_NOISE, "%s %lx %x rc:%d\n", data, x, w, rc);
	}
	debug_log(DEBUG_NOISE, "\n write over\n");
	fd = fileno(fp);
	
	if ( (rc = fsync(fd)) != 0) {
		fclose(fp);
		debug_log(DEBUG_ERROR, "Fsync %s Failed errno:%d.\n", realpathp, errno);
		return -1;
	}
	
	fclose(fp);

	return 0;
}


/**********************************************************
函数名称：writeblock_url_parse
函数功能：解析writeblock_url_parse方法
函数入参：getbuf: http://10.10.10.254:10008/writeblock?filename=/media/000.dab&org_offset=99&len=40&data=f4ba430012f8aba3a123705009c9e7aaabacadae&flag=end
函数返回值：0 OK
			1 FAIL
			filename 返回解析得到的文件路径
			offset 返回解析得到的 文件偏移量字符串
			length 返回解析得到的 写入长度字符串
			write_data 返回解析得到的 写入数据字符串
			jquery 返回解析得到的jquery字符串
**********************************************************/
int writeblock_url_parse(char *getbuf, char **filename, char **offset, char **length, char **write_data, char **jquery, char **http_header)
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
		debug_log(DEBUG_ERROR, "writeblock file token not exist.\n");
		goto fail;
	}
	
	if (ptr = strchr(*filename, '&')) { //从左向右找& 找到&后改为'\0'
		*ptr = '\0';//截取filename字符串
	} else {
		debug_log(DEBUG_ERROR, "writeblock http data format error. \n");
		goto fail;
	}

	if (ptr = strstr(*filename+strlen(*filename)+1, OFFSET_TOKEN)) {
		*offset = ptr + strlen(OFFSET_TOKEN);
	} else {
		debug_log(DEBUG_ERROR, "writeblock offset token not exist.\n");
		goto fail;
	}
	
	if (ptr = strchr(*offset, '&')) {	//从左向右找& 找到&后改为'\0'
		*ptr = '\0';//截取offset字符串
	} else {
		debug_log(DEBUG_ERROR, "writeblock http data format error. \n");
		goto fail;
	}

	if (ptr = strstr(*offset+strlen(*offset)+1, BLOCK_LEN_TOKEN)) {
		*length = ptr + strlen(BLOCK_LEN_TOKEN);
	} else {
		debug_log(DEBUG_ERROR, "writeblock offset not exit.\n");
		goto fail;
	}
	
	if (ptr = strchr(*length, '&')) {	//从左向右找& 找到&后改为'\0'
		*ptr = '\0';//截取offset字符串
	} else {
		debug_log(DEBUG_ERROR, "download dir str end not exist. \n");
		goto fail;
	}

	if (ptr = strstr(*length+strlen(*length)+1, WRITE_TOKEN)) {
		*write_data = ptr + strlen(WRITE_TOKEN);
	} else {
		debug_log(DEBUG_ERROR, "writeblock write data not exist.\n");
		goto fail;
	}
	
	if (ptr = strchr(*write_data, '&')) {	//从左向右找& 找到&后改为'\0'
		*ptr = '\0';//截取offset字符串
	} else {
		debug_log(DEBUG_ERROR, "download dir str end not exist. \n");
		goto fail;
	}

	return 0;
	
fail:
	return -1;
}

void writeblock_method(char *http_request, cJSON *json, char **jquery, char **http_header)
{
	int ret;
	char *dir = NULL;
	char *filename = NULL, *offset_str = NULL, *length_str = NULL;
	char *endptr;
	struct timeval tv;
	long offset, length;
	char *read_result = NULL;
	char *write_data = NULL;
	
	ret = writeblock_url_parse(http_request, &filename, &offset_str, &length_str, &write_data, jquery, http_header);
	if (ret < 0) {
		debug_log(DEBUG_ERROR, "Parse list Method Failed.\n");
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");
		cJSON_Error(json, Error_WriteBlockMethod, jquery);
		goto end;
	}
	
	if (g_update_time) {
		gettimeofday(&g_tv, NULL);
		g_time_stop = g_tv.tv_sec*1000 + g_tv.tv_usec/1000;
		g_time2 = g_time_stop - g_time_start;
	}

	debug_log(DEBUG_TRACE, "filename:\n%s\n", filename);
	debug_log(DEBUG_TRACE, "offset:\n%s\n", offset_str);
	debug_log(DEBUG_TRACE, "length:\n%s\n", length_str);
	debug_log(DEBUG_TRACE, "write data:\n%s\n", write_data);
	debug_log(DEBUG_TRACE, "jquery:\n%s\n", *jquery);
	debug_log(DEBUG_TRACE, "http_header:\n%s\n", *http_header);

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

	length = strtol(length_str, &endptr, 10);	//有无必要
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

	if (writeblock(filename, g_mount_point, offset, length, write_data) ) {
		cJSON_AddStringToObject(json, "msg", "OK");
		cJSON_AddStringToObject(json, "status", "fail");
		cJSON_Error(json, Error_WriteBlock);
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

