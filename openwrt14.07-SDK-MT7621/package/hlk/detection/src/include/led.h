#ifndef _HLK_LED_
#define _HLK_LED_

#define GPIO_WLED 44 //44
#define GPIO_DEV	"/dev/gpio"

#define LED_NET_STATUS		44
#define LED_NET_CONFIG		44
#define LED_NET_DATA		44	//43


enum NetStatus {
	NET_SCAN1,	//配网阶段
	NET_SCAN2,
	NET_CONFIG_OK,
	NET_CONNECTED,

	NET_DISCONNECT,
	NET_COMMUNICATING,
	NET_NO_COMMUNICAT,
	
	NET_DEBUG_BLINK_ON,
	NET_DEBUG_BLINK_OFF,
	NET_WIFI_AUTO_SCAN,			//AP配网的第一阶段 扫描并连接手机热点
	NET_WIFI_AUTO_WAIT_CONFIG,	//AP配网的第二阶段 已经连上手机热点， 正在等待用户通过微信配网
	NET_WIFI_AUTO_WX_CONFIGING,	//AP配网的第三个阶段 用户通过微信配网， 
	NET_FIRMWARE_UPDATING,
	NET_FIRMWARE_UPDATE_FAIL,
	NET_FIRMWARE_UPDATE_SUCCESS,
	NET_MAX
};

typedef struct {
	int gpio;			//gpio number (0 ~ 23)
	unsigned int on;		//interval of led on
	unsigned int off;		//interval of led off
	unsigned int blinks;		//number of blinking cycles
	unsigned int rests;		//number of break cycles
	unsigned int times;		//blinking times
} ralink_gpio_led_info;


#define RALINK_GPIO_LED_INFINITY	4000

#define RALINK_GPIO_LED_SET		    0x41
#define RALINK_GPIO_SET_DIR_OUT		0x12
#define	RALINK_GPIO_SET				0x21
#define	RALINK_GPIO_CLEAR			0x31
#define	RALINK_GPIO_READ_BIT		0x04

#ifndef offsetof
#define offsetof(s, m)   (size_t)&(((s *)0)->m)
#endif


struct led_control_s {
	int method;
	enum NetStatus status;
	int pri;	//led控制优先级	pri值越小 优先级越高
	int new_pri;	// 修改优先级 pri表示 原有优先级 new_pri表示 修改为新的优先级 新的优先级只能小于原优先级 且 pri应该大于等于 当前控制的优先级

	int type;	//1. 配网状态 2. 网络状态 3. 数据传输状态
	enum NetStatus NetWorkstatus;	//保存上一次网络状态
	enum NetStatus DataStatus;		//保存上一次数据传输状态
	enum NetStatus ConfigStatus;	//保存上一次配网状态
};

/******************************************************
	灯优先级控制
	AIRKISS
	DOWNLOAD
	HTTP_SERVER
******************************************************/
enum led_ctrl_pri {
	LED_PRI_AIRKISS,		//处于airkiss进程控制
	LED_PRI_UPDATE, 		//固件更新中
	LED_PRI_DOWNLOADING,	//donwloading
	LED_PRI_PROCESS,		//process
	LED_PRI_HTTPSERVER,		//httpserver 检查联网状态
	LED_PRI_NONE			//不控制
};

#define LED_CTRL_PATH "/tmp/.led_control_path"



extern int net_status_show(enum NetStatus status);
extern int led_ctrl_send_msg(enum NetStatus status, int pri, int new_pri);

#endif //_HLK_LED_
