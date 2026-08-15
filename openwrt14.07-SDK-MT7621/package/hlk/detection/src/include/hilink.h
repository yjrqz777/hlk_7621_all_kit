#ifndef _H_HILINK_H_
#define _H_HILINK_H_

struct wifi_message {
	char ssid[32];
	char passwd[32];
	char AutoMode[16];
	char EncType[16];
	char Channel[16];
};

#define WIFI_AUTO_FIFO "/tmp/.wifi_fifo"

#endif //_H_HILINK_H_
