#include <stdlib.h>
#include <stdio.h>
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

#include "common.h"

char wifi_ip[16] = {0};

int wifi_get_ip(void)
{
	int fd;
	int sock;
    int res = -1;
    struct ifreq ifr;
    char cmd[256];
	int count = 0;

    sock = socket(AF_INET, SOCK_STREAM, 0);
	if (sock > 0) {
	    strcpy(ifr.ifr_name, "apcli0");
	    res = ioctl(sock, SIOCGIFADDR, &ifr);

		if (res == 0) {
			strcpy(wifi_ip, inet_ntoa(((struct sockaddr_in*)&ifr.ifr_addr)->sin_addr));
		    debug_log(DEBUG_DEBUG, "IP: %s\n", wifi_ip);
		} else {
			debug_log(DEBUG_DEBUG, "Get IP Failed."); count++;
		}

		close(sock);
	}

	return res;
}

int wifi_ap_connect(char *ssid, char *pwd, char *AutoMode, char *EncType, char *Chan, int killudhcpc)
{
	int ret;
	char cmd[256];
	int i = 0;
	int pid;
	char linked_ssid[32] = {0};
	
	do_system("iwpriv apcli0 set ApCliEnable=0");
	do_system("ifconfig apcli0 0.0.0.0");
	
	do_system("iwpriv apcli0 set ApCliSsid=%s", ssid);
	if (strcmp(AutoMode, "OPEN") != 0) {
		do_system("iwpriv apcli0 set ApCliWPAPSK=%s", pwd);
	} else {
		//do_system("iwpriv apcli0 set ApCliWPAPSK=");
	}
	do_system("iwpriv apcli0 set ApCliAuthMode=%s", AutoMode);	//此处有个问题 如果在配置AutoMode之前配置了EncType 则配置的加密类型不对 
	do_system("iwpriv apcli0 set ApCliEncrypType=%s", EncType);	//如果只配置一遍AutoMode 和EncType 则会造成 在关联AP时 出现 加密模式不匹配的问题
	do_system("iwpriv apcli0 set ApCliAuthMode=%s", AutoMode);
	do_system("iwpriv apcli0 set ApCliEncrypType=%s", EncType);
	do_system("iwpriv apcli0 set Channel=%s", Chan);

	do_system("kill -9 `pidof udhcpc` 2>&1 > /dev/null");
	do_system("rm -f /var/run/udhcpc.pid");
	
	do_system("iwpriv apcli0 set ApCliEnable=1");
	do_system("ifconfig apcli0 down;sleep 1;ifconfig apcli0 up");
	
	do {
		ret = iwpriv_get_apcli_status(ssid);
		//ret = iwpriv_get_linked_ap(linked_ssid);
		i++;
		sleep(1);
	} while (ret && i < 12); //检查10秒钟 关联不上 退出

	if (ret == 0) {
		int i = 0;
		
		//使用fork 来控制udhcpc
		pid = vfork();
		if (pid == -1) {
			//error
			return -1;
		} else if (pid == 0) {	
			char * argv[] = {"udhcpc", "-i", "apcli0", "-s" "/sbin/udhcpc.sh", "-p", "/var/run/udhcpc.pid", NULL};
			//sub process 子进程 启动下载进程
			//处理 文件锁文件， 防止wget长时间不退出 而父进程遇到bug 退出导致 文件锁无法解锁导致无法再次拉起server
			//子进程打开文件锁 防止 父进程意外挂掉 无法拉起
			//
			debug_log(DEBUG_NOISE, "Close LOCK FILE\n");
			if (execvp("/sbin/udhcpc", argv) != 0) {
				debug_log(DEBUG_ERROR, "execvp failed %n\n", errno);
			}
		}

		ret = -1;
		do  {
			debug_log(DEBUG_NOISE, "Uhcpc Notify Then Get Ip \n");
			if ( 0 == (ret = wifi_get_ip()) ) {
				break;
			}
			
			sleep(1);
			debug_log(DEBUG_NOISE, "Wait Udhcpc Notify To Get Ip PID %d\n", getpid());
		} while (i++ < 180);
	}

	//while ( (WIFI_NOT_STORE == killudhcpc)  && (0 == ProcessIsRun("udhcpc")) ) {
	//	do_system("kill -9 `cat /var/run/udhcpc.pid`");
	//}

	return 0;
}

int wifi_no_scan_config(char *ssid, char *pwd, int channel, int killudhcpc, unsigned char *mac_filter)
{
	int ret;
	char cmd[256];
	int i = 0, j;
	int pid;
	char AutoMode[20] = {0}, EncType[20]= {0};
	char Chan[4+1] = {0};
	int associate = 0;
	int scan_ch;
	
	do_system("iwpriv apcli0 set ApCliEnable=0");
	do_system("ifconfig apcli0 0.0.0.0");
	
	do_system("iwpriv apcli0 set ApCliSsid=%s", ssid);
		
	if (pwd != NULL) {
		if (pwd[0] != '\0') {
			debug_log(DEBUG_DEBUG, "NO SCAN CONFIG have pwd %s\n", pwd);
			do_system("iwpriv apcli0 set ApCliWPAPSK=%s", pwd);
			//如果填写了密码 默认为 路由有加密 AutoMode 设置为
			strcpy(AutoMode, "WPA2PSK");
			strcpy(EncType, "AES");
		} else {
			debug_log(DEBUG_DEBUG, "NO SCAN CONFIG no pwd %s channel:%d\n", pwd, channel);
			//do_system("iwpriv apcli0 set ApCliWPAPSK=");
			strcpy(AutoMode, "OPEN");
			strcpy(EncType, "NONE");
		}
	} else {
		debug_log(DEBUG_DEBUG, "NO SCAN CONFIG no pwd is null\n", pwd);
		//do_system("iwpriv apcli0 set ApCliWPAPSK=");
		strcpy(AutoMode, "OPEN");
		strcpy(EncType, "NONE");
	}
	
	do_system("iwpriv apcli0 set ApCliAuthMode=%s", AutoMode);	//此处有个问题 如果在配置AutoMode之前配置了EncType 则配置的加密类型不对 
	do_system("iwpriv apcli0 set ApCliEncrypType=%s", EncType);	//如果只配置一遍AutoMode 和EncType 则会造成 在关联AP时 出现 加密模式不匹配的问题
	do_system("iwpriv apcli0 set ApCliAuthMode=%s", AutoMode);
	do_system("iwpriv apcli0 set ApCliEncrypType=%s", EncType);

	do_system("kill -9 `pidof udhcpc` 2>&1 > /dev/null");
	do_system("rm -f /var/run/udhcpc.pid");

	for (i = 0; i < 3; i++) {
		if (0 == i) {
			scan_ch = channel;
		} else if (1 == i) {
			if ( (channel - 1) > 0)
				scan_ch = channel - 1;
		} else if (2 == i) {
			if ( (channel + 1) < 13 )
				scan_ch = channel + 1;
		}
		
		debug_log(DEBUG_DEBUG, "channel :%d\n", scan_ch);

		sprintf(Chan, "%d", scan_ch);
		do_system("iwpriv apcli0 set Channel=%s", Chan);
		debug_log(DEBUG_DEBUG, "");
		
		do_system("iwpriv apcli0 set ApCliEnable=1");
		debug_log(DEBUG_DEBUG, "");

		j = 0;
		do {
			debug_log(DEBUG_DEBUG, "");
			ret = iwpriv_get_apcli_status(ssid);
			j++;
			sleep(1);
		} while (ret && j < 10); //等待关联成功
		debug_log(DEBUG_DEBUG, "");
		
		if (ret == 0) {
			//切换channel
			debug_log(DEBUG_DEBUG, "");
			associate = 1;
			break;
		}
		
		do_system("iwpriv apcli0 set ApCliEnable=0");
	}
	debug_log(DEBUG_DEBUG, "");

	if (associate) {
		//使用fork 来控制udhcpc
		pid = vfork();
		if (pid == -1) {
			//error
			return -1;
		} else if (pid == 0) {	
			char * argv[] = {"udhcpc", "-i", "apcli0", "-s" "/sbin/udhcpc.sh", "-p", "/var/run/udhcpc.pid", NULL};
			//sub process 子进程 启动下载进程
			//处理 文件锁文件， 防止wget长时间不退出 而父进程遇到bug 退出导致 文件锁无法解锁导致无法再次拉起server
			//子进程打开文件锁 防止 父进程意外挂掉 无法拉起
			//
			debug_log(DEBUG_NOISE, "Close LOCK FILE\n");
			if (execvp("/sbin/udhcpc", argv) != 0) {
				debug_log(DEBUG_ERROR, "execvp failed %n\n", errno);
			}
		}
	
		ret = -1;
		i = 0;
		do	{
			debug_log(DEBUG_NOISE, "Uhcpc Notify Then Get Ip \n");
			if ( 0 == (ret = wifi_get_ip()) ) {
				break;
			}
			
			sleep(1);
			debug_log(DEBUG_NOISE, "Wait Udhcpc Notify To Get Ip PID %d\n", getpid());
		} while (i++ < 50);
		
		while ( WIFI_NOT_STORE == killudhcpc ) {
			do_system("kill -9 `pidof udhcpc`");
		}
	}
	debug_log(DEBUG_DEBUG, "");

	return ret;
}



int wifi_config(char *ssid, char *pwd, int channel, int store, unsigned char *mac_filter)
{
	int ret;
	int nvram_id;
	char AutoMode[20] = {0}, EncType[20]= {0};
	
	char Channel[4+1] = {0};
	
	(void)iwpriv_set_sitesurvey();
	sleep(2);
	ret = iwpriv_get_sitesurvey(ssid, AutoMode, EncType, Channel, mac_filter);
	if (ret != 0) {
		//如果 路由关闭了WIFI广播，不定期发BEACON
		//return wifi_no_scan_config(ssid, pwd, channel, store, mac_filter);
		return ret;
	}
		
	debug_log(DEBUG_DEBUG, "AutoMode:%s EncType:%s %p\n", AutoMode, EncType, pwd);
	
	ret = wifi_ap_connect(ssid, pwd, AutoMode, EncType, Channel, store);
	if (ret < 0) {
		return -1;
	}

	if ( WIFI_STORE == store) {
#if 0
		nvram_id = getNvramIndex("2860");
		if (nvram_id == -1) {
			return -1;
		}
		
		nvram_init(nvram_id);
		nvram_bufset(nvram_id, "AutoChannelSelect", "0");
		nvram_bufset(nvram_id, "Channel", Channel);
		nvram_bufset(nvram_id, "ApCliAuthMode", AutoMode);
		nvram_bufset(nvram_id, "ApCliEncrypType", EncType);
		nvram_bufset(nvram_id, "ApCliDefaultKeyID", "1");
		nvram_bufset(nvram_id, "ApCliKey1Type", "1");
		nvram_bufset(nvram_id, "ApCliKey2Type", "1");
		nvram_bufset(nvram_id, "ApCliKey3Type", "1");
		nvram_bufset(nvram_id, "ApCliKey4Type", "1");
		nvram_bufset(nvram_id, "ApCliKey1Str", "1");
		nvram_bufset(nvram_id, "ApCliKey2Str", "1");
		nvram_bufset(nvram_id, "ApCliKey3Str", "1");
		nvram_bufset(nvram_id, "ApCliKey4Str", "1");			
		nvram_bufset(nvram_id, "ApCliSsid", ssid);
		if (strcmp(AutoMode, "OPEN") != 0) {
			nvram_bufset(nvram_id, "ApCliWPAPSK", pwd);
		}
		nvram_bufset(nvram_id, "ApCliEnable", "1");
			
		nvram_commit(nvram_id);
		
		nvram_close(nvram_id);
#endif
	}

	return 0;
}

