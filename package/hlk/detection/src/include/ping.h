#ifndef _H_SER2NET_PING_H_
#define _H_SER2NET_PING_H_

#include <sys/time.h>

struct network_probe_data {
	int type;
	char addr[16];
	char host[64];
	struct timeval timeout;
	int ping_internal;
	int timeout_count;
};

extern void (*ping_res_target)(int status);	//0： timeout 1：ping ok
extern void *network_probe_thread(void *arg);
extern struct network_probe_data g_network_probe_data;

#endif

