#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <errno.h>
#include <syslog.h>

#include <netdb.h>
#include <arpa/inet.h>

#include <linux/tcp.h>
#include <linux/socket.h>
#include <linux/serial.h>
#include <linux/if_ether.h> 
/*MAC*/
#include <net/if.h> 
#include <netinet/in.h>


int hlk_write(int fd, char *buf, int len)
{
	int ret;
	int offset = 0;


	do {
		ret = write(fd, buf+offset, len-offset);
		if (ret < 0) {
			if (EINTR == errno || EAGAIN == errno) {
				syslog(LOG_DEBUG, "Write Error1 :%d ret:%d", errno, ret);
				continue;
			} else {
				syslog(LOG_DEBUG, "Write Error2 :%d ret:%d", errno, ret);
				return -1;
			}
		}
		offset += ret;
	} while (offset < len);

	return 0;
}

int hlk_read(int fd, char *buf)
{
	int ret;
	int offset = 0;

	do {
		ret = read(fd, buf+offset, 256-offset);
		if (ret < 0) {
			if (EINTR == errno || EAGAIN == errno) {
				syslog(LOG_DEBUG, "Read Error1 :%d ret:%d", errno, ret);
				continue;
			} else {
				syslog(LOG_DEBUG, "Read Error2 :%d ret:%d", errno, ret);
				continue;
				return -1;
			}
		}
		offset += ret;
	} while (ret > 0);

	return offset;
}

int hlk_read_termin(int fd, char *buf, char *ter)
{
	int i;
	int ret;
	int offset = 0;
	char *tmp_str[256] = {0};

	while (1) {
		ret = read(fd, buf+offset, 256-offset);
		if (ret < 0) {
			if (0 == errno) {
				//syslog(LOG_DEBUG, "read 1 return:%d Error:%d", ret, errno);
				continue;
			} else if (EINTR == errno || EAGAIN == errno || errno == EWOULDBLOCK) {
				syslog(LOG_DEBUG, "read 2 return:%d Error:%d", ret, errno);
				continue;
			} else {
				syslog(LOG_DEBUG, "read 3 return:%d Error:%d", ret, errno);
				return -1;
			}
		}
		offset += ret;
		//syslog(LOG_DEBUG, "read offset:%d", offset);

		memcpy(tmp_str, buf, offset);
		tmp_str[offset] = '\0';
		if (strstr(tmp_str, ter) != NULL)
			break;
		memset(tmp_str, 0, offset);
	}

	buf[offset] = '\0';

	return offset;
}

int is_ip(char *str)
{
	int a, b, c, d;
	
	//判断是否是点分十进制的IP
	if ( 4 == sscanf(str, "%d.%d.%d.%d", &a, &b, &c, &d)) {
        if ( a >= 0 && a <= 255 &&
			 b >= 0 && b <= 255 &&
         	 c >= 0 && c <= 255 &&
         	 d >= 0 && d <= 255 ) {
            return 1;
        } else {
            return 0;
        }
    }
	
	return 0;
}

int host_parse(char *host_str)
{
	int rc;
	char *ip = NULL, *tmp;
	struct addrinfo hint;
	struct addrinfo *used_res;
	struct addrinfo *result = NULL;
	memset(&hint, 0 , sizeof(hint));
	
	hint.ai_family = AF_INET;
	hint.ai_socktype = SOCK_STREAM;
	hint.ai_flags = AI_PASSIVE;	
	hint.ai_protocol = 0;	/* Any protocol */
	rc = getaddrinfo(host_str, NULL, &hint, &result);
	if (rc || !result) {
		return NULL;
	}
	
	used_res = result;
	//((struct sockaddr_in *)(used_res->ai_addr))->sin_addr.s_addr;
	tmp= inet_ntoa(((struct sockaddr_in *)(used_res->ai_addr))->sin_addr);
	if (tmp != NULL ) {
		ip = strdup(tmp);
	}
	
	return ip;

}


