#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <pthread.h>
#include <syslog.h>

#include <fcntl.h>

#include <errno.h>

#include "common.h"
#include "led.h"

extern int net_status_show(enum NetStatus status);

ralink_gpio_led_info led_scan1 = {LED_NET_CONFIG, 1, 1, 3, 10, RALINK_GPIO_LED_INFINITY};	//2慢闪 表示正在扫描
ralink_gpio_led_info led_scan2 = {LED_NET_CONFIG, 2, 1, 5, 10, RALINK_GPIO_LED_INFINITY};	//3慢闪 表示正在配置WIFI
ralink_gpio_led_info led_config_ok = {LED_NET_CONFIG, 3, RALINK_GPIO_LED_INFINITY, 5, 10, RALINK_GPIO_LED_INFINITY};	//熄灭 表示配网成功 HTTP_SERVER接管

ralink_gpio_led_info led_net_disconnected = {LED_NET_STATUS, 8, 8, 1, 1, RALINK_GPIO_LED_INFINITY};	//长灭 表示网络不通
ralink_gpio_led_info led_net_connected = {LED_NET_STATUS, RALINK_GPIO_LED_INFINITY, 1, 5, 10, RALINK_GPIO_LED_INFINITY};	//常亮 表示 网络通畅

ralink_gpio_led_info led_communicating    = {LED_NET_DATA, 7, 7, RALINK_GPIO_LED_INFINITY, 1, RALINK_GPIO_LED_INFINITY};	//慢闪 正在和 服务器通信
ralink_gpio_led_info led_no_communicating = {LED_NET_DATA, 1, RALINK_GPIO_LED_INFINITY, 10, RALINK_GPIO_LED_INFINITY, RALINK_GPIO_LED_INFINITY};	//关闭闪烁 表示没有数据通信

ralink_gpio_led_info led_wifi_auto_scan = {LED_NET_CONFIG, 5, 5, 1, 1, RALINK_GPIO_LED_INFINITY};	//1慢闪 表示AP配网正在扫描
ralink_gpio_led_info led_wifi_auto_wait_config = {LED_NET_CONFIG, 1, 1, 3, 10, RALINK_GPIO_LED_INFINITY};	//2慢闪 表示AP配网正在扫描
ralink_gpio_led_info led_wifi_auto_wx_configing = {LED_NET_CONFIG, 2, 1, 6, 9, RALINK_GPIO_LED_INFINITY};	//3慢闪 表示正处于微信配网状态

ralink_gpio_led_info led_debug_blink_on  = {44, 10, 10, RALINK_GPIO_LED_INFINITY, 1, RALINK_GPIO_LED_INFINITY};	//慢闪
ralink_gpio_led_info led_debug_blink_off = {44, 1, RALINK_GPIO_LED_INFINITY, 10, 1, RALINK_GPIO_LED_INFINITY};	//快闪 debug用途


ralink_gpio_led_info led_updating	  	 = {LED_NET_DATA, 9, 9, RALINK_GPIO_LED_INFINITY, 4, RALINK_GPIO_LED_INFINITY};	//慢闪 正在升级中
ralink_gpio_led_info led_update_success	 = {LED_NET_DATA, 1, 1, 4, 2, RALINK_GPIO_LED_INFINITY};	//两闪 表示升级成功
ralink_gpio_led_info led_update_fail	 = {LED_NET_STATUS, 1, RALINK_GPIO_LED_INFINITY, 1, RALINK_GPIO_LED_INFINITY, RALINK_GPIO_LED_INFINITY};	//长灭 表示升级失败


struct led_control_s *cur_ctrl = NULL;

int led_ctrl_listen(void)
{
	int fd, len, err, rval;
	struct sockaddr_un un;

	/* create a UNIX domain stream socket */
	if( (fd = socket(AF_UNIX, SOCK_STREAM, 0)) < 0)
		return -1;
	
	unlink(LED_CTRL_PATH);    /* in case it already exists */

	/* fill in socket address structure */
	memset(&un, 0, sizeof(un));
	
	un.sun_family = AF_UNIX;
	strcpy(un.sun_path, LED_CTRL_PATH);
	
	len = offsetof(struct sockaddr_un, sun_path) + strlen(LED_CTRL_PATH);

	/* bind the name to the descriptor */
	if (bind(fd, (struct sockaddr *)&un, len) < 0) {
		rval = -2;
		goto errout;
	}

	/* tell kernel we're a server */
	if (listen(fd, 5) < 0) {
		rval = -3;
		goto errout;
	}
	
	return fd;

errout:
	err = errno;
	
	close(fd);
	errno = err;
	
	return rval;
}

//麦芽智能需求， 需要在通信时快闪， 无数据通信时 常亮， 断网时 全灭
// LED设置优先级，
//1. airkiss 进程大于 http_server
//2. 直接携带 LED控制优先级、
//1. airkiss 进程大于http_server进程
//2. http_server中， 后台 优先级大于前台优先级。
//3. LED状态保存功能。 确保无任务时常亮， 有任务时长闪，无网时慢闪， 有网时恢复原状态
void led_ctrl_proc(struct led_control_s *led_ctrl)
{
	int gpio_fd;
	ralink_gpio_led_info *led_info;

	//启动后 状态为NULL， 当HTTP_server启动后  会向LED_CONTROL 发送命令 控制常亮
	if (NULL == cur_ctrl) {
		cur_ctrl = malloc(sizeof(struct led_control_s));
		cur_ctrl->status = NET_MAX;
		cur_ctrl->ConfigStatus = NET_MAX;
		cur_ctrl->NetWorkstatus = NET_MAX;
		cur_ctrl->DataStatus = NET_MAX;
		
	} else {
		/*减少LED控制打印*/
		cur_ctrl->status = led_ctrl->status;
		switch (led_ctrl->status) {
			case NET_SCAN1:
			case NET_SCAN2:
			case NET_CONFIG_OK:
				if (cur_ctrl->ConfigStatus == led_ctrl->status) {
					return;
				}
				cur_ctrl->ConfigStatus = led_ctrl->status;
				break;
			case NET_CONNECTED:
			case NET_DISCONNECT:
				if (cur_ctrl->NetWorkstatus == led_ctrl->status) {
					return;
				}
				cur_ctrl->NetWorkstatus = led_ctrl->status;
				break;
			case NET_COMMUNICATING:
			case NET_NO_COMMUNICAT:
				if (cur_ctrl->DataStatus == led_ctrl->status) {
					return;
				}
				cur_ctrl->DataStatus = led_ctrl->status;
				break;
		}

	}
	
	//memcpy(cur_ctrl, led_ctrl, sizeof(struct led_control_s));
	//cur_ctrl->pri = led_ctrl->new_pri;	//把当前优先级设置为 新的优先级

	switch (cur_ctrl->status) {
		case NET_SCAN1:
			led_info = &led_scan1;
			debug_log(DEBUG_TRACE, "Led Ctrl: Airkiss Scan Wifi Stage1.\n");
			break;
		case NET_SCAN2:
			led_info = &led_scan2;
			debug_log(DEBUG_TRACE, "Led Ctrl: Airkiss Scan Wifi Stage2.\n");
			break;
		case NET_CONFIG_OK:
			led_info = &led_config_ok;
			debug_log(DEBUG_TRACE, "Led Ctrl: Airkiss Scan Wifi Ok.\n");
			break;
		case NET_CONNECTED:
			led_info = &led_net_connected;
			debug_log(DEBUG_TRACE, "Led Ctrl: Always On.\n");
			break;
		case NET_DISCONNECT:
			led_info = &led_net_disconnected;
			debug_log(DEBUG_TRACE, "Led Ctrl: NetWork DisConnect.\n");
			break;
		case NET_COMMUNICATING:
			led_info = &led_communicating;
			debug_log(DEBUG_TRACE, "Led Ctrl: Slow Flash.\n");
			break;
		case NET_NO_COMMUNICAT:
			led_info = &led_no_communicating;
			break;
		case NET_DEBUG_BLINK_ON:
			debug_log(DEBUG_TRACE, "Led Ctrl: Debug .\n");
			led_info = &led_debug_blink_on;
			break;
		case NET_DEBUG_BLINK_OFF:
			led_info = &led_debug_blink_off;
			break;
		case NET_WIFI_AUTO_SCAN:
			led_info = &led_wifi_auto_scan;
			break;
		case NET_WIFI_AUTO_WAIT_CONFIG:
			led_info = &led_wifi_auto_wait_config;
			break;
		case NET_WIFI_AUTO_WX_CONFIGING:
			led_info = &led_wifi_auto_wx_configing;
			break;
		case NET_FIRMWARE_UPDATING:
			led_info = &led_updating;
			break;
		case NET_FIRMWARE_UPDATE_SUCCESS:
			led_info = &led_update_success;
			break;
		case NET_FIRMWARE_UPDATE_FAIL:
			led_info = &led_update_fail;
			break;
		default:
			return;
	}
	
	gpio_fd = open(GPIO_DEV, O_RDONLY);
	if (gpio_fd < 0) {
		return;
	}
	
	ioctl(gpio_fd, RALINK_GPIO_LED_SET, led_info);
	
	close(gpio_fd);

	return;
}

void led_ctrl_recv(int listenfd)
{
	struct sockaddr_un un;
	int clifd, len;
	struct led_control_s ctrl;
	int size;
	
	len = sizeof(un);
	if ( (clifd = accept(listenfd, (struct sockaddr *)&un, &len)) < 0) {
		debug_log(DEBUG_ERROR, "");
		return;    /* often errno=EINTR, if signal caught */
	}
	
	if ( (size = read(clifd, &ctrl, sizeof(struct led_control_s))) != sizeof(struct led_control_s)) {
		
		debug_log(DEBUG_ERROR, "read size:%d", size);
		goto end;
	}
	
	//debug_log("status :%d pri :%d new_pri:%d method:%d\n", ctrl.status, ctrl.pri, ctrl.new_pri, ctrl.method);

	if (ctrl.method == 0) {
		led_ctrl_proc(&ctrl);
	} else {
	}

end:
	if (clifd > 0) {
		close(clifd);
	}

	return;
}

void *led_control_task(void * arg)
{
	int fd;
	
	fd = led_ctrl_listen();
	if (fd <= 0) {
		pthread_exit(NULL);
	}

	while (1) {
		led_ctrl_recv(fd);
	};

	pthread_exit(NULL);
}

#define LED_CTRL_PATH "/tmp/.led_control_path"

int led_ctrl_send_msg(enum NetStatus status, int pri, int new_pri)
{
	int fd, len, err = 0, rval = 0;
	struct sockaddr_un un;
	struct led_control_s msg;

	/* create a UNIX domain stream socket */
	if ( (fd = socket(AF_UNIX, SOCK_STREAM, 0)) < 0) {
		return -1;
	}

	/* fill socket address structure with server's address */
	memset(&un, 0, sizeof(un));
	un.sun_family = AF_UNIX;
	strcpy(un.sun_path, LED_CTRL_PATH);
	len = offsetof(struct sockaddr_un, sun_path) + strlen(LED_CTRL_PATH);

	if (connect(fd, (struct sockaddr *)&un, len) < 0) {
		rval = -1;
		goto errout;
	}

	msg.method = 0;
	msg.status = status;
	msg.pri = pri;
	msg.new_pri = new_pri;
	write(fd, &msg, sizeof(struct led_control_s));
errout:
	err = errno;
	close(fd);
	errno = err;
	
	return rval;
}
