#ifndef _H_HTTP_SERVER_H_
#define _H_HTTP_SERVER_H_

#include "list.h"
#include "cJSON.h"

#define CHIP_7621_STR "MT7621"
#define CHIP_7628_STR "MT7628"
#define CHIP_7688_STR "MT7688"

#define cJSONErrorObjStr "Error"

enum ErrCode {
	Error_OK = 0,			//OK
	Error_DownloadMethod,	//下载GET方法错误
	Error_url_illegal,		//url非法
	Error_dir_illegal,		//dir目录非法
	Error_jquery_illegal,	//callback非法
	Error_http_header_illegal,	//5		//http头非法
	Error_Downloadfilename_illegal,		//下载名称非法
	Error_DownloadIng,					//正在下载
	Error_Mount,						//点读笔挂载错误
	Error_Mount_UnMount,				//点读笔未挂载
	Error_Mount_MultMountPoint,	//10	//出现多个挂载点
	Error_Dir,							//目录错误
	Error_DownloadFail,					//下载失败
	Error_DownloadTimeout,				//下载超时
	Error_Length,						//长度错误
	Error_Offset,		//15			//便宜错误

	Error_ListMethod,					//列表GET方法错误
	Error_ReadBlockMethod,				//读数据GET方法错误
	Error_ReadBlock,					//读数据错误
	
	Error_WriteBlockMethod,				//写数据GET方法错误
	Error_WriteBlock,	//20			//写数据失败

	Error_ProcessBarMethod,				//进度条GET方法错误
	Error_ProcessBarQuery,				//进度条查询失败
	Error_NotDownload,					//未下载
	Error_DownloadProcessHasQuit,		//下载进程退出错误
	
	Error_RenameMthod,	//25			//重命名GET方法错误
	Error_FileNotExist,					//文件不存在错误

	Error_GetDeviceIdMethod,			//获取设备ID GET方法错误
	Error_DeviceNotFound,				//未发现设备ID

	Error_DELMthod,						//删除文件方法错误

	Error_WiFiScanMethod,//30			//WIFi扫描方法错误
	Error_WiFiScan,						//WIFi扫描失败

	Error_WiFiSetMethod,				//WIFi扫描方法错误
	Error_WiFiSet,						//WIFi设置失败

	Error_UpdateMethod,					//Update方法错误
	Error_UpdateServerConnectFail,//35	//Update连接服务器失败

	Error_GetVersionMethod,				//获取固件版本号错误

	Error_UpdateMethode,				//固件更新方法错误
	Error_UpdateDownloadFail,			//固件下载失败	
	Error_UpdateDownloadtimeout,		//固件下载超时

	Error_UpdateQueryMethod,//40		//固件升级查询方法错误
	Error_UpdateQueryFail,				//固件升级查询失败

	
	Error_UpdateFirmwareDecryptFail,	//固件解密失败
	Error_UpdateFirmwareIllagle,		//固件非法
	Error_UpdateNoUpdate,				//未升级固件
	Error_UpdateFirmwareGetVersionFail,//45  //获取下载固件中的版本失败
	Error_UpdateFirmwareGetMd5Fail,		//固件下载文件中的MD5失败
	Error_UpdateFirmwareMd5Fail,		//固件MD5解析失败
	Error_UpdateFirmwareCalcMd5Fail,	//计算解密后的固件MD5错误
	Error_UpdateFirmwareMd5NotMatch,	//MD5不匹配
	Error_Updating,//50						//固件更新中
	Error_GetVersionNewVersionError,	//服务器给定的 固件版本号不符合要求

	Error_RebootMethod,					//重启方法错误
	
	Error_UpdateGetFirmLengthFail,		//下载固件前获取固件文件长度失败
	Error_UpdateCreateDownloadThreadFail,		//创建下载线程失败
	Error_DownloadGetLengthFail,//55		//下载文件前获取文件长度失败
	Error_DownloadProcessCreateFail,	//进程创建失败
	Error_UpdateGetFirmLength64KAlign,//57		//固件长度未64K对齐
	Error_UpdateNotRestoreFactory,//		//烧录flash失败， 未恢复为初始的Factory分区
	
	Error_UpdateGetFirmwareTypeErr,//		//未知的固件类型
	Error_Unknown,						//未知错误
	//向后添加 
	Error_MAX
};

struct download_info {
	char filepath[256];	//下载文件名
	unsigned char tmp_filepath[256];
	unsigned int FileLength;
	int sockfd;
	unsigned int current_length;	//下载进度
	char jquery[2048];	//cache信息， 用来保持会话
	time_t startTime;	//下载启动时间
	int timeout; 	//超时时间
	pid_t download_pid;	//下载线程
	int error;
	int rate;
	int resId;
};

struct cJSON_obj_info {
	cJSON *obj;
	char type;
	struct list_head next;
};

extern struct download_info *info;

extern int run_fd;
extern int bind_sock;

struct http_method {
	char method_name[32];
	void (*func)(char *http_request, cJSON *json, char **jquery, char **http_header);
};

#define WAN_PORT "apcli0"
#define APCLI_INTERFACE "apcli0"

#define MAC_ADDR_LENGTH 18
#define IP_ADDR_LENGTH 16

#define METHOD_OFFSET 5
#define URL_TOKEN "url="
#define DIR_TOKEN "dst_dir="
#define END_TOKEN "flag=end"
#define ECHO_TOKEN "HTTP/1.0 200 ok\n\n"
#define FILENAME_TOKEN "filename="
#define OFFSET_TOKEN "org_offset="
#define BLOCK_LEN_TOKEN "len="
#define WRITE_TOKEN "data="
#define CHANGENAME_TOKEN "changedname="
#define CALLBACK_TOKEN "callback="
#define HTTP_HEADER_TOKEN "HTTP/"
#define NEW_VERSION_TOKEN "newversion="

#define DOWNLOAD_REV_ID_TOKEN	"resId="

#define HTTP_HEADER_STR \
"HTTP/1.1\r\n"\
"Host: 192.168.16.254:10008\r\n" \
"Connection: keep-alive\r\n"\
"Cache-Control: no-cache\r\n"\
"User-Agent: Mozilla/5.0 (Windows NT 6.1; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/70.0.3538.77 Safari/537.36\r\n"\
"Accept: */*\r\n"\
"Accept-Encoding: gzip, deflate\r\n"\
"Accept-Language: zh-CN,zh;q=0.9,en;q=0.8""\r\n"

//需要MT7628保证只有一个USB口， 另外， 需要保证一定是挂载到/media/sda1上
//问题：
//确认： 1 在向点读笔中写入数据时，断开点读笔，会出现什么情况
#define USB_MOUNT_PATH "/media/sd"	//点读笔TF卡的挂载路径
#define READ_PEN_DEVICE "/dev/sd"
#define FIRMWARE_START "HLK-Factory-FirmWare-"

#define DIR_MODE 0666


#define FIRMWARE_UPDATE_STATUS_KEY "FirmwareUpdateStatus"
#define FIRMWARE_UPDATE_FIRMWARE_TYPE "FirmwareType"
#define FIRMWARE_UPDATE_PROCESS_BAR_KEY "ProcessBar"
#define FIRMWARE_UPDATE_FAIL_REASON "FirmwareUpdateFailReason"

#define FIRMWARE_CHECK_MD5_KEY		"hlkcheckmd5res"

extern char g_mount_point[256];
extern char g_file_system_type[256];
extern enum led_ctrl_pri led_pri;
extern struct list_head cJSON_list;
extern struct list_head cJSON_wifiscan_list;
extern int g_update_time;	//上报消耗时间

extern struct timeval g_tv;
extern unsigned long g_time_start, g_time_stop;
extern unsigned long g_time1, g_time2, g_time3, g_time4, g_time5, g_time6;
extern int http_run;
extern struct update_info *g_update_info;

extern int is_downloading(void);

extern void download_method(char *http_request, cJSON *json, char **jquery, char **http_header);
extern void listfile_method(char *http_request, cJSON *json, char **jquery, char **http_header);
extern void readblock_method(char *http_request, cJSON *json, char **jquery, char **http_header);
extern void writeblock_method(char *http_request, cJSON *json, char **jquery, char **http_header);
extern void rename_method(char *http_request, cJSON *json, char **jquery, char **http_header);
extern void processbar_method(char *http_request, cJSON *json, char **jquery, char **http_header);
extern void getdeviceid_method(char *http_request, cJSON *json, char **jquery, char **http_header);
extern void delfile_method(char *http_request, cJSON *json, char **jquery, char **http_header);
extern void wifiscan_method(char *http_request, cJSON *json, char **jquery, char **http_header);
extern void wifiset_method(char *http_request, cJSON *json, char **jquery, char **http_header);
extern void default_method(char *http_request, cJSON *json, char **jquery, char **http_header);
extern void getversion_method(char *http_request, cJSON *json, char **jquery, char **http_header);
extern void update_method(char *http_request, cJSON *json, char **jquery, char **http_header);
extern void UpdateQuery_method(char *http_request, cJSON *json, char **jquery, char **http_header);
extern void reboot_method(char *http_request, cJSON *json, char **jquery, char **http_header);

extern int update_init(void);


extern void http_get_download_file_length(char *url, long *FileLength);

extern pthread_mutex_t update_lock;


extern void download_init(void);
extern int download_query(unsigned long *ratio);
extern int delfile(char *filename, char *mount_point, char *dir);
extern void *led_control_task(void * arg);
extern char *factory_server;
extern void *serial_commit_to_server(void *arg);
extern int ping_thread_run;
extern unsigned int pthread_is_alive(pthread_t tid);
extern int g_update_ok;	//升级成功置位
extern pthread_t g_check_network_tid;
extern void hlk_get_chip_id(void);
extern char chipname[8];
extern int flash_init_info(void);
extern unsigned char* flash_read2(int offset, int count);
extern int hlk_mac_invalid(void);

#endif
