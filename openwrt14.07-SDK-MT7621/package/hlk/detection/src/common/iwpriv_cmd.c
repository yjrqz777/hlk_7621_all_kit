#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include <sys/time.h>
#include <signal.h>
#include "pthread.h"
#include <sys/socket.h>
#include <linux/wireless.h>
#include <sys/ioctl.h>
#include <linux/if_ether.h>
#include <arpa/inet.h>
#include <errno.h>
#include <sys/select.h>
#include <sys/time.h>
#include <sys/types.h>
#include <unistd.h>
#include <sys/time.h>
#include <stdarg.h> 

#include "common.h"

#if 0
struct	iw_priv_args	//<linux/wireless.h>
{
	__u32		cmd;		/* Number of the ioctl to issue */
	__u16		set_args;	/* Type and number of args */
	__u16		get_args;	/* Type and number of args */
	char		name[16];	/* Name of the extension */
};
#endif


#ifndef SIOCDEVPRIVATE
#define SIOCDEVPRIVATE				0x8BE0
#define SIOCIWFIRSTPRIV				SIOCDEVPRIVATE
#endif

#ifndef RTPRIV_IOCTL_GSITESURVEY
#define RTPRIV_IOCTL_GSITESURVEY					(SIOCIWFIRSTPRIV + 0x0D)
#endif

#ifndef RTPRIV_IOCTL_SET
#define RTPRIV_IOCTL_SET			(SIOCIWFIRSTPRIV + 0x02)
#endif

#ifndef RTPRIV_IOCTL_GSITESURVEYCH
#define RTPRIV_IOCTL_GSITESURVEYCH (SIOCIWFIRSTPRIV + 0x1E)
#endif

#ifndef RTPRIV_IOCTL_GET_LINKED_AP
#define RTPRIV_IOCTL_GET_LINKED_AP (SIOCIWFIRSTPRIV + 0x1C)
#endif

#define WIFI_IWPRIV_BUFFER_LENGTH 10240

char iwpriv_buffer[WIFI_IWPRIV_BUFFER_LENGTH] = {0};

//根据iwconfig的ioctl接口 获取到apcli连接状态 代替check_wifi_associated函数使用的iwconfig apcli0命令来获取apcli的状态
int iwpriv_get_apcli_status(char *ssid)
{
#ifndef IW_ESSID_MAX_SIZE
#define IW_ESSID_MAX_SIZE 32
#endif
	struct iwreq wrq;
	int sock;
	char essid[IW_ESSID_MAX_SIZE+1] = {0};

	/* Get ESSID */
	wrq.u.essid.pointer = essid;
	wrq.u.essid.length = IW_ESSID_MAX_SIZE + 1;
	wrq.u.essid.flags = 0;
	strncpy(wrq.ifr_name, "apcli0", IFNAMSIZ);

	sock = socket(PF_INET, SOCK_DGRAM, IPPROTO_IP);
	if (sock > 0) {
		int ret;
		ret = ioctl(sock, SIOCGIWESSID, (void *)&wrq);
		if (0 == ret) {
			if (wrq.u.essid.length != 0) {
				debug_log(DEBUG_DEBUG, "probe ssid:%s, APCLI connect ssid :%s length:%d\n", ssid, wrq.u.essid.pointer, wrq.u.essid.length); 
				if (strstr(ssid, wrq.u.essid.pointer) != NULL) {
					close(sock);
					return 0;
				}
			} else {
				debug_log(DEBUG_DEBUG, "---------------probe ssid failed\n");
			}
		}
		
		close(sock);
	}

	return -1;
}


int iwpriv_set_sitesurvey(void)
{	
	//节省开销 使用系统调用 代替使用system创建子进程的方式
	int sock;
	int ret;
	struct iwreq wrq;

	memset(&wrq, 0, sizeof(struct iwreq));
	strncpy(wrq.ifr_name, "apcli0", IFNAMSIZ);
	
	wrq.u.data.pointer = iwpriv_buffer;
	wrq.u.data.length = WIFI_IWPRIV_BUFFER_LENGTH;
	sprintf(wrq.u.data.pointer, "SiteSurvey=1");

	sock = socket(PF_INET, SOCK_DGRAM, IPPROTO_IP);
	if (sock > 0) {
		ret = ioctl(sock, RTPRIV_IOCTL_SET, (void *)&wrq);	//kernel Set_SiteSurvey_Proc ap_cfg.c
		if (ret != 0) {
			debug_log(DEBUG_DEBUG, "RTPRIV_IOCTL_SET Fail.\n");
		}
		
		close(sock);
	}
	
	return 0;
}

/*
*	kernel RTPRIV_IOCTL_GSITESURVEY->CMD_RTPRIV_IOCTL_GSITESURVEY->RTMPIoctlGetSiteSurvey
*
*/
int iwpriv_get_sitesurvey(char *hot_ssid, char *AutoMode, char *EncType, char *Channel, unsigned char *mac_filter)
{
	struct iwreq wrq;
	int sock;
	char *p, *buf;
	//"Ch", "SSID", "BSSID", "Security", "Siganl(%)", "W-Mode", " ExtCH"," NT"
	char ch[4+1], ssid[50+1], security[23+1], signal[9+1], mode[7+1], extch[7+1], net_type[3+1];
	unsigned char bssid[6];
	
	memset(&wrq, 0, sizeof(struct iwreq));
	strncpy(wrq.ifr_name, "apcli0", IFNAMSIZ);

	wrq.u.data.pointer = iwpriv_buffer;
	wrq.u.data.length = WIFI_IWPRIV_BUFFER_LENGTH;
	memset(wrq.u.data.pointer, 0, WIFI_IWPRIV_BUFFER_LENGTH);
	sprintf(wrq.u.data.pointer, "get_site_survey");

	sock = socket(PF_INET, SOCK_DGRAM, IPPROTO_IP);
	if (sock > 0) {
		int ret;
		ret = ioctl(sock, RTPRIV_IOCTL_GSITESURVEY, (void *)&wrq);
		if (0 == ret) {
			//读取 wrq.u.data.pointer中的 wifi热点
			buf = wrq.u.data.pointer;
			
			do {
				p = strchr(buf, '\n');
				if (p != NULL) {
					*p = '\0';
				}

				////"Ch", "SSID", "BSSID", "Security", "Siganl(%)", "W-Mode", " ExtCH"," NT"
				//"%-4s%   -50s%    -20s%       -23s%     -9s%        -7s%      -7s%    -3s\n"
				memset(ch, 		0, 4+1);
				memset(ssid, 	0, 50+1);
				memset(bssid, 	0, 6);
				memset(security,0, 23+1);
				memset(signal,  0, 9+1);
				memset(mode,	0, 7+1);
				memset(extch,	0, 7+1);
				memset(net_type,0, 3+1);
				
				memcpy(ch, 		buf, 4);
				memcpy(ssid, 	buf+4, 50);
				//memcpy(bssid, 	buf+4+50, 20);
				sscanf(buf+4+50, "%2x:%2x:%2x:%2x:%2x:%2x", &bssid[0], &bssid[1], &bssid[2], &bssid[3], &bssid[4], &bssid[5]);
				memcpy(security,buf+4+50+20, 23);
				memcpy(signal,  buf+4+50+20+23, 9);
				memcpy(mode,	buf+4+50+20+23+9, 7);
				memcpy(extch,	buf+4+50+20+23+9+7, 7);
				memcpy(net_type,buf+4+50+20+23+9+7+7, 3);
#if 0
				debug_log(DEBUG_DEBUG, "Channel:%s", ch);
				debug_log(DEBUG_DEBUG, "Bssid: %2x:%2x:%2x:%2x:%2x:%2x", bssid[0], bssid[1], bssid[2], bssid[3], bssid[4], bssid[5]);
				debug_log(DEBUG_DEBUG, "Security:%s", security);
				debug_log(DEBUG_DEBUG, "Signal:%s", signal);
				debug_log(DEBUG_DEBUG, "Mode:%s", mode);
				debug_log(DEBUG_DEBUG, "Extch:%s", extch);
				debug_log(DEBUG_DEBUG, "NetType:%s", net_type);
#endif

				if ( (strstr(ssid, hot_ssid) != NULL) || ( (mac_filter != NULL) &&  (memcmp(bssid, &mac_filter[6], 6) == 0) ) ) {
					
					debug_log(DEBUG_DEBUG, "Channel:%s Ssid:%s Hot Ssid:%s security:%s ssid len:%d security len:%d ch len :%d", ch, ssid, hot_ssid, security, strlen(ssid), strlen(security), strlen(ch));
					
					if( (strstr(security, "none")) || (strstr(security, "NONE")) || (strstr(security, "OPEN")) ) {
						
						strcpy(AutoMode, "OPEN");
						strcpy(EncType, "NONE");
					} else if ((strstr(security,"WEP"))) {
						strcpy(AutoMode, "SHARED");
						strcpy(EncType, "WEP");
					} else if ((strstr(security,"WPA2"))) {
						
						if ((strstr(security,"TKIP"))) {
							
							strcpy(AutoMode, "WPA2PSK");
							strcpy(EncType, "TKIP");
						} else {
							strcpy(AutoMode, "WPA2PSK");
							strcpy(EncType, "AES");
							debug_log(DEBUG_DEBUG, "AutoMode :%s EncType:%s\n", AutoMode, EncType);
						}
					} else if ((strstr(security,"WPA"))) {
						if ((strstr(security,"TKIP"))) {
							
							strcpy(AutoMode, "WPAPSK");
							strcpy(EncType, "TKIP");
						} else {
						
							strcpy(AutoMode, "WPAPSK");
							strcpy(EncType, "AES");
						}
					} else {
						strcpy(AutoMode, "WPA2PSK");
						strcpy(EncType, "AES");
					}


					close(sock);
					
					strcpy(Channel, ch);
					
					return 0;
				}
				
				buf += strlen(buf)+1;
				
			} while ( p != NULL);
		}
				
		close(sock);
	}

	return -1;
}

/*
*	kernel RTPRIV_IOCTL_GSITESURVEYCH->CMD_RTPRIV_IOCTL_GSITESURVEYAPCH->RTMPIoctlGetSiteSurveyChannel
*
*/
int iwpriv_get_sitesurveyCh(int *ch_status)
{	
	//节省开销 使用系统调用 代替使用system创建子进程的方式
	int sock;
	int ret;
	struct iwreq wrq;

	memset(&wrq, 0, sizeof(struct iwreq));
	strncpy(wrq.ifr_name, "apcli0", IFNAMSIZ);
	
	wrq.u.data.pointer = iwpriv_buffer;
	wrq.u.data.length = WIFI_IWPRIV_BUFFER_LENGTH;
	sprintf(wrq.u.data.pointer, "get_site_survey_ch");

	sock = socket(PF_INET, SOCK_DGRAM, IPPROTO_IP);
	if (sock > 0) {
		ret = ioctl(sock, RTPRIV_IOCTL_GSITESURVEYCH, (void *)&wrq);	//kernel Set_SiteSurvey_Proc ap_cfg.c
		if (ret != 0) {
			debug_log(DEBUG_DEBUG, "RTPRIV_IOCTL_GSITESURVEYCH Fail.\n");
		} else {
			memcpy(ch_status, wrq.u.data.pointer, sizeof(int)*13);
			debug_log(DEBUG_TRACE, "\n 1:%d 2:%d 3:%d 4:%d 5 :%d 6:%d 7:%d 8 %d 9:%d 10:%d 11:%d 12:%d 13:%d Return Length:%d\n", 
					   ch_status[1], ch_status[2], ch_status[3], ch_status[4], 
					   ch_status[5], ch_status[6], ch_status[7], ch_status[8], 
					   ch_status[9], ch_status[10],ch_status[11],ch_status[12], ch_status[13], wrq.u.data.length);
		}
		
		close(sock);
	}
	
	return 0;
}

int iwpriv_set_channel(int channel)
{
	int sock;
	int ret;
	struct iwreq wrq;
	
    char cmd[128] = "\0";

	memset(&wrq, 0, sizeof(struct iwreq));
	strncpy(wrq.ifr_name, "ra0", IFNAMSIZ);
	wrq.u.data.pointer = cmd;
	sprintf(wrq.u.data.pointer, "Channel=%d", channel);

	sock = socket(PF_INET, SOCK_DGRAM, IPPROTO_IP);
	if (sock > 0) {
		ret = ioctl(sock, SIOCIWFIRSTPRIV + 0x02, (void *)&wrq);
		
		close(sock);
	}
	
    return 0;
}

/* Get ESSID */
char *iwpriv_get_conn_ssid(char *ssid)
{
#ifndef IW_ESSID_MAX_SIZE
#define IW_ESSID_MAX_SIZE 32
#endif
	struct iwreq wrq;
	int sock;
	char essid[IW_ESSID_MAX_SIZE+1] = {0};
	int ret;

	wrq.u.essid.pointer = essid;
	wrq.u.essid.length = IW_ESSID_MAX_SIZE + 1;
	wrq.u.essid.flags = 0;
	strncpy(wrq.ifr_name, "apcli0", IFNAMSIZ);

	sock = socket(PF_INET, SOCK_DGRAM, IPPROTO_IP);
	if (sock > 0) {
		ret = ioctl(sock, SIOCGIWESSID, (void *)&wrq);
		close(sock);
		if ( (0 == ret) && (wrq.u.essid.length != 0) ) {
			debug_log(DEBUG_TRACE, "APCLI connect ssid :%s length:%d\n", wrq.u.essid.pointer, wrq.u.essid.length); 
			strcpy(ssid, wrq.u.essid.pointer);
			return ssid;
		}
	}

	return NULL;
}


int iwpriv_get_linked_ap(char *ssid)
{
	//节省开销 使用系统调用 代替使用system创建子进程的方式
	int sock;
	int ret = -1;
	struct iwreq wrq;

	memset(&wrq, 0, sizeof(struct iwreq));
	strncpy(wrq.ifr_name, "apcli0", IFNAMSIZ);

	wrq.u.data.pointer = iwpriv_buffer;
	wrq.u.data.length = WIFI_IWPRIV_BUFFER_LENGTH;
	sprintf(wrq.u.data.pointer, "get_linked_ap");
	memset(wrq.u.data.pointer, 0, WIFI_IWPRIV_BUFFER_LENGTH);

	sock = socket(PF_INET, SOCK_DGRAM, IPPROTO_IP);
	if (sock > 0) {
		ret = ioctl(sock, RTPRIV_IOCTL_GET_LINKED_AP, (void *)&wrq);	//kernel Set_SiteSurvey_Proc ap_cfg.c
		if (ret != 0) {
			debug_log(DEBUG_DEBUG, "RTPRIV_IOCTL_GET_LINKED_AP Fail.\n");
		} else {
			if (*(char *)wrq.u.data.pointer == '\0') {
				debug_log(DEBUG_DEBUG, "RTPRIV_IOCTL_GET_LINKED_AP disconnect.\n");
				ret = -1;
			} else {
				//debug_log(DEBUG_DEBUG, "RTPRIV_IOCTL_GET_LINKED_AP	%s.\n", wrq.u.data.pointer);
				
				//sprintf(msg, "%02X:%02X:%02X:%02X:%02X:%02X SSID:%s", PRINT_MAC(pEntry->Addr), pAd->ApCfg.ApCliTab[ifIndex].Ssid);
				sscanf(wrq.u.data.pointer+23, "%s", ssid);
				ret = 0;
			}
		}
		
		close(sock);
	}
	
	return ret;
}

