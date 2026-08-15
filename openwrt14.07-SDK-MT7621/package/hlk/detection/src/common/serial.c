#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <ctype.h>
#include <limits.h>
#include <stdarg.h>
#include <assert.h>
#include <stdint.h>
#include <errno.h>
#include <unistd.h>

#include <sys/types.h>
#include <sys/ioctl.h>
#include <sys/msg.h>
#include <sys/un.h>
#include <sys/stat.h>
#include <sys/time.h>

#include <termios.h>
#include <fcntl.h>
#include <syslog.h>
#include <signal.h>
#include <linux/serial.h>
#include "common.h"
#include "http_server.h"
#include "ping.h"

struct termios oldtio, options;

int serial_set_speci_baud(int fd, struct termios *options, int baud)
{
    struct serial_struct ss, ss_set;
	
	tcgetattr(fd, options);   

    //cfsetispeed(options, B38400);
    //cfsetospeed(options, B38400);

    tcflush(fd, TCIFLUSH); 			/*handle unrecevie char*/
    tcsetattr(fd, TCSANOW, options);

    if ((ioctl(fd, TIOCGSERIAL, &ss)) < 0 ) {
        return -1;
    }

    ss.flags = ASYNC_SPD_CUST;
    ss.custom_divisor = ss.baud_base / baud;
	
    ss.custom_divisor = 22;

	unsigned int x = (40000000*10/16/baud);
	ss.custom_divisor = (x/10);
	
	if ( (x % 10) > 4 )
		ss.custom_divisor++;

    ioctl(fd,TIOCSSERIAL, &ss);

    ioctl(fd, TIOCGSERIAL, &ss_set);
	
    return 0;
}


int Serial_Config(int fd)
{
	unsigned char  *para;
	speed_t speed;
	int Baud = 256000;
	unsigned char parity = 'n';
	unsigned char stop_bit = 1;
	unsigned char Data_size = 8;
	unsigned char local_XON_XOFF;
	unsigned char local_FLOW_CONTROL_;


	tcgetattr(fd, &oldtio);
    tcgetattr(fd, &options);

   	fcntl(fd,F_SETFL,0);
	fcntl(fd,F_SETFL,FNDELAY) ;
   	
	options.c_iflag = 0;
	options.c_oflag = 0;
	options.c_lflag = 0;
	
	options.c_cc[VTIME]    = 20;

	options.c_cc[VMIN]     = 0;   //blocking read until 1 chars received 
	options.c_cflag = CS8 | CLOCAL | CREAD;

	options.c_cflag &= ~CSIZE;
	options.c_cflag |= CS8;

	options.c_cflag &= ~CSTOPB;

	speed = B38400;

	cfsetispeed(&options, speed);
	
	tcsetattr(fd, TCSAFLUSH, &options);

	tcflush(fd, TCIOFLUSH); 
	
	serial_set_speci_baud(fd, &options, Baud);

	return 0;
}


#define SERVER_CONFIRM ""
void *serial_commit_to_server(void *arg)
{
	int sd;
	int ret;
	int maxfd = 0;
	char flashid[9] = {0};
	char buf[256] = {0};
	char flashid_str[256] = {0};
	fd_set select_fds;
	struct timeval timeout;
	char *ip;
	char *ptr;
	
	sd = open("/dev/ttyS0", O_RDWR|O_NOCTTY|O_NDELAY);
	if (sd > 0) {
		Serial_Config(sd);
	}
	
	factory_get_flashid(flashid);

	bytetostr(flashid, flashid_str, 8);

	strcat(flashid_str, "\r\n");
	strcpy(buf, "Key:");
	strcat(buf, flashid_str);
	strcpy(flashid_str, buf);
	syslog(LOG_DEBUG, "Send Com:%s", buf);
	write(sd, buf, strlen(buf));

	while (1) {
		FD_ZERO(&select_fds); 
		FD_SET(sd, &select_fds); 
		maxfd = sd+1;

		timeout.tv_sec = 3;
		timeout.tv_usec = 0;

		ret = select(maxfd+1, &select_fds, NULL, NULL, &timeout);
		if (ret < 0) {
			close(sd);
			return;
		}
		//if (g_update_ok)	//只在测试时注释掉 做循环升级测试
		//	break;

		if (ret == 0) {
			//syslog(LOG_DEBUG, "Send Com:%s", flashid_str);
			write(sd, flashid_str, strlen(flashid_str));
			continue;
		}
		
		if (!pthread_is_alive(g_check_network_tid)) {
			//如果线程消失
			g_check_network_tid = 0;
		}

		if (FD_ISSET(sd, &select_fds)) {
			ret = hlk_read_termin(sd, buf, "\r\n");
			if (ret < 0) {
				syslog(LOG_DEBUG, "com read Fail");
				continue;
			}
			if ( (strstr(buf, "ServerOk") != NULL) ) {
				if (0 == g_check_network_tid) {
					char *host = NULL;
					//parse Ip
					ip = strchr(buf, ':');
					ip++;
					ptr = strrchr(ip, '\r');
					if (ptr != NULL) *ptr = '\0';
					syslog(LOG_DEBUG, "%s Com Recv Server :%s\n", buf, ip);
					
					if (!is_ip(ip)) {
						//解析host
						host = host_parse(ip);
						if (NULL == host)
							continue;
					}
					if (factory_server != NULL) free(factory_server);

					if (host) {
						factory_server = strdup(host);
						g_network_probe_data.type = 2;	//1 是点分十进制IP		2. 使用host
					} else {
						factory_server = strdup(ip);
						g_network_probe_data.type = 1;	//1 是点分十进制IP		2. 使用host
					}
						
					//启动 ping线程
					
					strcpy(g_network_probe_data.addr, factory_server);
					g_network_probe_data.timeout.tv_sec = 10;
					g_network_probe_data.timeout.tv_usec = 0;
					g_network_probe_data.ping_internal = 1000*1000;
					ping_thread_run = 1;
					pthread_create(&g_check_network_tid, NULL, network_probe_thread, (void *)&g_network_probe_data);
					(void)pthread_detach(g_check_network_tid);
				}
				//break;
			} 
		}
	}

	return NULL;
}

