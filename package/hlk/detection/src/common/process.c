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

int run_fd = -1;	//文件锁

void do_system(char *fmt, ...)
{
	va_list ap;
	char cmd[256];

	va_start(ap, fmt);
	vsprintf(cmd, fmt, ap);
	va_end(ap);
	
	sprintf(cmd, "%s", cmd);
	system(cmd);

	return;
}

int ProcessIsRun(char *proc)
{
    FILE* fp = NULL; 
    int count = 1; 
    int BUFSZ = 100;
    char buf[BUFSZ]; 
    char command[64]; 
 
    sprintf(command, "ps | grep %s| wc -l", proc); 

    if( (fp = popen(command,"r")) == NULL) { 
        debug_log(DEBUG_DEBUG, "popen err\r\n");
        return -1;
    } 
	
    if( (fgets(buf, BUFSZ, fp)) != NULL) { 
        count = atoi(buf); 
    } 
    
    pclose(fp); 
        
    if ( (count - 2) == 0) {
        return -1;
    }
	debug_log(DEBUG_DEBUG, "count :%d %s", count, proc);

	return 0;
}

int PidIsRun(int pid)
{
	DIR *			dirHandle;	/* 目录句柄   */
	struct dirent * dirEntry;	/* 单个目录项 */
	char pid_str[64];
	int ret = -1;

	if ( ( dirHandle = opendir( "/proc" ) ) == NULL ) {
		return( -1 );
	}
	sprintf(pid_str, "%d", pid);
	
	chdir( "/proc" );
	while ( ( dirEntry = readdir( dirHandle ) ) != NULL ) {
		if ( (isdigit(dirEntry->d_name[0]) != 0) && !strcmp(dirEntry->d_name, pid_str) ){
			ret = 0;
			break;
		}
	}
	
	closedir( dirHandle );
	
	return ret;
}


/************************************
*函数功能：防止进程多开
*	使用Liunx的文件锁机制实现
*
************************************/
int process_run_lock(char *pid_file)
{
	char buf[16];
  
	run_fd = open(pid_file, O_RDWR | O_CREAT, 0666);
	if (run_fd < 0) {
		debug_log(DEBUG_ERROR, "open %s fail\n", pid_file);
		exit(1);
	}
	
	if (flock(run_fd, LOCK_EX|LOCK_NB) < 0) {
		debug_log(DEBUG_ERROR, "lock %s fail\n", pid_file);
	
		close(run_fd);
		exit(1);
	}
	
	ftruncate(run_fd, 0);  //设置文件的大小为0
	
	sprintf(buf, "%ld", (long)getpid());
	
	write(run_fd, buf, strlen(buf) + 1);

	if (flock(run_fd, LOCK_EX|LOCK_NB) < 0) {
		debug_log(DEBUG_ERROR, "lock %s fail\n", pid_file);
		exit(1);
	}
	
	fcntl(run_fd, F_SETFD, FD_CLOEXEC);
	
	return 0;
}

void process_run_unlock(void)
{
	/*清理文件锁*/
	if (run_fd > 0) {
		flock(run_fd, LOCK_EX|LOCK_NB);
		close(run_fd); run_fd = -1;
	}
}

