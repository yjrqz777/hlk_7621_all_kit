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
#include <pthread.h>
#include <syslog.h>
#include <signal.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <sys/prctl.h>

#include <linux/tcp.h>
#include <linux/socket.h>
#include <linux/serial.h>
#include <linux/if_ether.h> 

#include <sys/socket.h>
#include <net/if.h> 
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/ip_icmp.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "common.h"


#include "ping.h"

#define NIPQUAD(addr) \
    ((unsigned char *)&addr)[0], \
    ((unsigned char *)&addr)[1], \
    ((unsigned char *)&addr)[2], \
    ((unsigned char *)&addr)[3]


//#include "ser2net.h"
#include "hlk_timer.h"

static struct timeval last;
void (*ping_res_target)(int status) = NULL;

//校验和计算
unsigned short calc_cksum(char *buff,int len)
{
    int blen = len;
    unsigned short *mid = (unsigned short*)buff;
    unsigned short te = 0;
    unsigned int sum = 0;
 
    while(blen > 1) {
       sum += *mid++;
       blen -= 2; 
    }
	
    if(blen == 1) {  
       te = *(unsigned char*)mid;
       te  = (te << 8) & 0xff;
       sum += te;                
    }
	
    sum = (sum >> 16) + (sum&0xffff); 
    sum += sum >>16;  
	
    return (unsigned short)(~sum);
}
 
static void icmp_packet(char *buff,int len,int id,int seq)
{
    struct timeval *tval = NULL;
    struct icmp *icmp = (struct icmp*)buff;
   
    icmp->icmp_type = 8; //ECHO REQUEST
    icmp->icmp_code = 0;
    icmp->icmp_cksum = 0;  //first set zero
    icmp->icmp_id = id & 0xffff;
    icmp->icmp_seq = seq;
	
    tval = (struct timeval *)icmp->icmp_data;    
	
    gettimeofday(tval, NULL);//获得传输时间作为数据
 
    //计算校验和
    icmp->icmp_cksum = calc_cksum(buff, len);
	//syslog(LOG_DEBUG, "Send Icmp CheckSum:%x", icmp->icmp_cksum);
	
    return;
}

void print_icmp_pkt(char *pkt, int len)
{
	int i;
	char buf[256] = {0};
	char buf1[8] = {0};
	unsigned char *ptr = pkt;

	for (i = 0; i < len; i += 2) {
		sprintf(buf1, "%02x%02x ", (unsigned char)ptr[i], ptr[i+1]);
		if ( (i != 0) && (i % 16 == 0) ) {
			syslog(LOG_DEBUG, "%s", buf);
			memset(buf, 0, 256);
		}
		strcat(buf, buf1);
		memset(buf1, 0, 8);
	}

	return;
}
 
int parse_packet(char *buff, int len)
{
    struct timeval *val;
    struct timeval nv;
    struct icmp *icmp;
    struct iphdr *iphead = (struct iphdr *)buff;
	unsigned short ckc;
	char tmp[16] = {0};
 
    //跳过ip头
    icmp = (struct icmp *)(buff + sizeof(struct iphdr));

#if 1
	ckc = calc_cksum((char *)icmp, len - sizeof(sizeof(struct iphdr)));
	//syslog(LOG_DEBUG, "Recv Len:%d ipheader len:%d, IpDataLen :%d  Cacl Icmp CheckSum:%x", len, iphead->ihl<<2, ntohs(iphead->tot_len), ckc);
    //看传输回的包校验和是否正确
    if (ckc != 0) {
		syslog(LOG_DEBUG, "IP %d.%d.%d.%d > %d.%d.%d.%d: ICMP %s, id %d, seq %d, len %d", 
				NIPQUAD(iphead->saddr), NIPQUAD(iphead->daddr),
				(icmp->icmp_type == ICMP_ECHOREPLY)?"echo reply":(sprintf(tmp, "Type:%d", icmp->icmp_type),tmp), 
				ntohs(icmp->icmp_id), icmp->icmp_seq, len);
		print_icmp_pkt(buff, len);
       //return -1;
    }
#endif
	
    gettimeofday(&nv,NULL);
    val = (struct timeval *)icmp->icmp_data;
 
    if ( (icmp->icmp_type == ICMP_ECHOREPLY) && (icmp->icmp_id == getpid()) ) {
		//syslog(LOG_DEBUG, "Ping Ok type=%d	seq=%d id=%d pid=%d len:%d srcIp:%d.%d.%d.%d dstIp:%d.%d.%d.%d",icmp->icmp_type, icmp->icmp_seq, icmp->icmp_id, (getpid()&0xffff), len, NIPQUAD(iphead->saddr), NIPQUAD(iphead->daddr) );
		return 0;
	}
	//syslog(LOG_DEBUG, "Recv Ping Replay Icmp Type:%d recv len:%d srcIp:%d.%d.%d.%d dstIp:%d.%d.%d.%d", icmp->icmp_type, len,  NIPQUAD(iphead->saddr), NIPQUAD(iphead->daddr));
	
	return -1;
}
 
struct sockaddr *ping_ip(int skfd, char *ip, struct sockaddr *ping_addr)
{
    int ret;
    int addrlen = 0;
    char buff[64] = {0};
    struct sockaddr_in addr = {0};    
     
    addr.sin_addr.s_addr = inet_addr(ip);
    addr.sin_family = AF_INET;
	 
	icmp_packet(buff, 64, getpid(), 0);

    ret = sendto(skfd, buff, 64, 0, (struct sockaddr *)&addr, sizeof(addr)); 
    if (ret <= 0) {
		return NULL;
    }
	
	*ping_addr = *(struct sockaddr *)&addr;
    return ping_addr;
}

struct sockaddr *ping_host(int skfd, char *host_str, struct sockaddr *ping_addr)
{
	int rc;
    int ret;
    int addrlen = 0;
    char buff[64] = {0};
	struct addrinfo hint;
	struct addrinfo *used_res;
    struct sockaddr_in addr = {0};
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
	
    addr.sin_addr.s_addr = ((struct sockaddr_in *)(used_res->ai_addr))->sin_addr.s_addr;
	
    addr.sin_family = AF_INET;

	syslog(LOG_DEBUG, "ip addresss: %s\n", inet_ntoa(addr.sin_addr));

	freeaddrinfo(used_res);
	 
	icmp_packet(buff, 64, getpid(), 0);

    ret = sendto(skfd, buff, 64, 0, (struct sockaddr *)&addr, sizeof(addr)); 
    if (ret <= 0) {
		syslog(LOG_DEBUG, "Ping Send Failed");
		return NULL;
    }

	*ping_addr = *(struct sockaddr *)&addr;
    return ping_addr;
}

int ping_init_sock(void)
{
    int skfd;
     
    skfd = socket(PF_INET, SOCK_RAW, IPPROTO_ICMP);
    if (skfd < 0) {
        return -1;
    }
	
    return skfd;
}

int ping_thread_run = 0;

/*****************************************
* 函数名称 : network_probe_thread
* 函数功能 : 
* 函数入参 : 无
* 函数返回 : 无
*
*****************************************/
void *network_probe_thread(void *arg)
{
	int err = 0;
	int max_sock;
	fd_set read_set;
	int PingSock = -1;
	char recv_buf[256];
	struct timeval cur;
	struct sockaddr_in client;
	struct timeval select_timeout;
	struct sockaddr ping_rcv_addr;
	struct sockaddr *rc;
	socklen_t addrlen;
	
	struct network_probe_data custum_probe_data;

	memcpy(&custum_probe_data, arg, sizeof(struct network_probe_data));

	socklen_t len = sizeof(client);

	gettimeofday(&last, NULL);
	
	while (ping_thread_run) {

		FD_ZERO(&read_set);
		max_sock = 0;

		
		if (PingSock <= 0) {
			PingSock = ping_init_sock();
		}

		if (PingSock <= 0) {
			gettimeofday(&cur, NULL);
			goto sleep1;
		}

		if (1 == custum_probe_data.type) {
			printf("Connect IP :%s\n", custum_probe_data.addr);
			rc = ping_ip(PingSock, custum_probe_data.addr, &ping_rcv_addr);
		} else if (2 == custum_probe_data.type) {
			rc = ping_host(PingSock, custum_probe_data.host, &ping_rcv_addr);
		}

		if (NULL == rc) {
			gettimeofday(&cur, NULL);
			goto sleep1;
		}
		
		FD_SET(PingSock, &read_set);
		max_sock = PingSock;
		
		select_timeout.tv_sec = 1;
		select_timeout.tv_usec = 0;
		//select_timeout = custum_probe_data.timeout;
		
		err = select(max_sock+1, &read_set, NULL, NULL, &select_timeout);
		if (err < 0) {
			gettimeofday(&cur, NULL);
			if (PingSock > 0) {
				close(PingSock); PingSock = -1;
			}
			goto sleep1;
		}
		
		gettimeofday(&cur, NULL);

		if (err == 0) {
			//timeout
			goto sleep1;
		}
		
		if ( (PingSock > 0) && FD_ISSET(PingSock, &read_set)) {
			addrlen = sizeof(struct sockaddr);
			err = recvfrom(PingSock, recv_buf, sizeof(recv_buf), 0, rc, &addrlen);
			if (err > 0) {
                if (0 == parse_packet(recv_buf, err) ) {
					//ok
					if (ping_res_target != NULL) {
						
						//debug_log(DEBUG_DEBUG, "Ping %s Ok", custum_probe_data.addr);
						ping_res_target(0);
					}
					last = cur;
                }
			}
		}
		
sleep1:
		if ( (PingSock > 0) && (hilink_timerout(&last, &cur, &custum_probe_data.timeout) == 0) ) {
			//超时控制灯
			//debug_log(DEBUG_DEBUG, "Ping %s Timeout", custum_probe_data.addr);
			if (ping_res_target != NULL) {	//注册超时处理函数
				ping_res_target(1);
				if (PingSock > 0) {
					close(PingSock); PingSock = -1;
				}
			}
			last = cur;
		}
sleep2:
		usleep(custum_probe_data.ping_internal);
	}

end:
	if (PingSock > 0) {
		close(PingSock);
	}
	
	pthread_exit(NULL);
}

//探测 上报服务器是否可以ping通
//ping通后 进入上报流程




