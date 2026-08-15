#ifndef _H_WIFI_AUTO_H_
#define _H_WIFI_AUTO_H_

#include <syslog.h>

enum DEBUG_LEVEL {
	DEBUG_OFF,
	DEBUG_ERROR,
	DEBUG_DEBUG,
	DEBUG_TRACE,
	DEBUG_INFO,
	DEBUG_NOISE,
	DEBUG_MAX
};

#define UDHCPC_KILL 1
#define UDHCPC_RESERVER 0

#define WIFI_STORE 1
#define WIFI_NOT_STORE 0

extern int debug_level;

#define LOGFILE "/dev/console"

#define debug_log(debug, fmt, arg...) \
do {\
	if (debug <= debug_level) {\
		FILE *log_fp = fopen(LOGFILE, "a+"); \
		fprintf(log_fp, "%s:%s:%d:" fmt "\n", __FILE__, __func__, __LINE__, ##arg); \
		fclose(log_fp); \
	}\
	syslog(LOG_DEBUG, fmt, ##arg);\
} while (0)

extern int iwpriv_get_apcli_status(char *ssid);
extern int iwpriv_set_sitesurvey(void);
extern int iwpriv_get_sitesurvey(char *hot_ssid, char *AutoMode, char *EncType, char *Channel, unsigned char *mac_filter);
extern int iwpriv_get_sitesurveyCh(int *ch_status);
extern int iwpriv_set_channel(int channel);
extern char *iwpriv_get_conn_ssid(char *ssid);
extern int iwpriv_get_linked_ap(char *ssid);


extern int wifi_config(char *ssid, char *pwd, int channel, int store, unsigned char *mac_filter);

extern int ProcessIsRun(char *proc);
extern void process_run_unlock(void);
extern int process_run_lock(char *pid_file);
extern void do_system(char *fmt, ...);
extern int PidIsRun(int pid);

extern unsigned long crc32(unsigned long crc, const unsigned char *buf, unsigned int len);


extern int h_errno;
extern char wifi_ip[16];

extern int hlk_write(int fd, char *buf, int len);
extern int factory_get_flashid(char *flashid);
extern void bytetostr(char *array, char *str, int len);
#endif

