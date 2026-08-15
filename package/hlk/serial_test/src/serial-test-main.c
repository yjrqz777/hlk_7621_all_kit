#include <stdio.h>
#include <termios.h>
#include <fcntl.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define TRUE 1
#define FALSE 0

#define COUNT_OF(arr)				(sizeof(arr) / sizeof(arr[0]))
#define MAX_BUFF_SIZE				512
#define FIFO_CTRL	"/tmp/hacsim.fifo"		//control file


int g_isRunning = 1;
int m_fd;
int m_isOpened = 0;
int uartrd_cnt = 0;						//uart read char number

char uartbuf[MAX_BUFF_SIZE];
int uart_open( char *uart_name );
int uart_close( void );
int setSpeed(int speed);
int setParity(int databits, int parity, int stopbits);
int uart_write(unsigned char *buffer, int bufferLength);
int uart_read(char *buffer, int bufferLength);
int uart_write_wrap(unsigned char *buf, int len);
int uart_init(int portId );


int main(int argc, char *argv[])
{
	unsigned char buf[ MAX_BUFF_SIZE ] = { 0x00 };
	int idx, ret, len;
	int mtfd;
	int slen;
	int portId = 0;
	int recv_cnt = 0;

	if ( 2 == argc ) {
		portId = *argv[1]-0x30;
	}
	printf("Port %d\n", portId);

	printf(  "***************************************************************************************\n"  );
	printf(  "The serial testapp, compile at %s %s\n\tStart uart test.....\n"  , __DATE__, __TIME__ );
	printf(  "***************************************************************************************\n"  );

	mkfifo( FIFO_CTRL, O_RDWR );
	
	if( -1 == uart_init( portId ) )
		return -1;

	for( ; ; ) {

		len = read(m_fd, buf, sizeof(buf));
		if (len > 0) {
			int i;

			time_t timeStamp;
			time (&timeStamp);
			recv_cnt += len;
			printf("%s  <- rx %d bytes: Total RecvCnt:%d\n", asctime(gmtime(&timeStamp)), len, recv_cnt);
			//for (i = 0; i < len; i++) {
			//	printf("%02x ", buf[i]);
			//}

			//printf("\r\n\r\n");
		}
		usleep( 1000000 );

		//unsigned char cmd[] = { 0xFE, 0x04, 0x25, 0x01, 0x00, 0x00, 0x00, 0x00  };
		//uart_write_wrap( cmd, sizeof(cmd));
	}
	
	return 0;
}



int uart_open( char *uart_name )
{
	if ( m_isOpened ) {
		printf("Open - Device is already opened!\n");
		return TRUE;
	}
	
	int fd = open( uart_name, O_NONBLOCK | O_RDWR);
	if (fd < 0) {
		printf("Open - Open device [%s] failed!\n", uart_name );
		return FALSE;
	}

	m_fd = fd;
	m_isOpened = TRUE;

	return TRUE;
}


int uart_close( void )
{
	if ( FALSE == m_isOpened ) {
		printf("Close - Device is already closed!\n");
		return TRUE;
	}

	close(m_fd);
	m_fd = -1;
	m_isOpened = FALSE;

	return TRUE;
}

int setSpeed(int speed)
{
	if ( FALSE == m_isOpened ) {
		printf( "SetSpeed - Device is not opened!\n" );
		return FALSE;
	}

	const int speed_arr[] = { B921600, B460800, B115200, B57600, B38400, B19200, B9600, B4800, B2400, B1200, B300, };
	const int name_arr[]  = {  921600,  460800, 115200,  57600,  38400,  19200,  9600,  4800,  2400,  1200,  300, };

	unsigned int i;
	int ret = 0;
	struct termios options;

	for (i = 0; i < COUNT_OF( speed_arr ); ++ i) {
		if (speed == name_arr[i]) {
			ret = tcgetattr(m_fd, &options);
			if (ret != 0) {
				return FALSE;
			}
			tcflush(m_fd, TCIOFLUSH);
			cfsetispeed(&options, speed_arr[i]);
			cfsetospeed(&options, speed_arr[i]);
			ret = tcsetattr(m_fd, TCSANOW, &options);
			return ((ret == 0) ? TRUE : FALSE);
		}
	}

	return FALSE;
}

int setParity(int databits, int parity, int stopbits)
{
	if ( FALSE == m_isOpened ) {
		printf("SetParity - Device is not opened!\n");
		return FALSE;
	}

	int ret = 0;
	struct termios options;

	ret = tcgetattr(m_fd, &options);
	if (ret != 0) {
		return FALSE;
	}

	options.c_cflag &= ~CSIZE;

	switch (databits) {
	case 7:
		options.c_cflag |= CS7;
		break;
	case 8:
		options.c_cflag |= CS8;
		break;
	default:
		return FALSE;
	}

	switch (parity) {
	case 'n':
	case 'N':
		options.c_cflag &= ~PARENB; /* Clear parity enable */
		options.c_iflag &= ~INPCK;  /* Enable parity checking */
		break;
	case 'o':
	case 'O':
		options.c_cflag |= (PARODD | PARENB);
		options.c_iflag |= INPCK;   /* Disnable parity checking */
		break;
	case 'e':
	case 'E':
		options.c_cflag |= PARENB;  /* Enable parity */
		options.c_cflag &= ~PARODD;
		options.c_iflag |= INPCK;   /* Disnable parity checking */
		break;
	case 'S':
	case 's':
		/*as no parity*/
		options.c_cflag &= ~PARENB;
		options.c_cflag &= ~CSTOPB;
		options.c_iflag |= INPCK;   /* Disnable parity checking */
		break;
	default:
		return FALSE;
	}

	switch (stopbits) {
	case 1:
		options.c_cflag &= ~CSTOPB;
		break;
	case 2:
		options.c_cflag |= CSTOPB;
		break;
	default:
		return FALSE;
	}

	/* Set raw mode. */
	options.c_lflag &= ~(ICANON | ECHO | ECHOE | ISIG); /*Input*/
	options.c_oflag &= ~OPOST;                          /*Output*/
	options.c_iflag &= ~(IXON | IXOFF | IXANY);

	/* Don't treat <CR> as <LF>.*/
	options.c_iflag &= ~(INLCR | ICRNL | IGNCR);
	options.c_oflag &= ~(ONLCR | OCRNL);

	tcflush(m_fd, TCIFLUSH);
	//options.c_cc[VTIME] = 150; /* Set timeout 15 seconds*/
	options.c_cc[VTIME] = 40; /* Set timeout 15 seconds*/
	options.c_cc[VMIN] = 0;    /* Update the options and do it NOW */

	ret = tcsetattr(m_fd, TCSANOW, &options);
	return ((ret == 0) ? TRUE : FALSE);
}

int uart_write(unsigned char *buffer, int bufferLength)
{
	if ( FALSE == m_isOpened ){
		printf("Write - Device is not opened!\n");
		return -1;
	}

	if (NULL == buffer || bufferLength <= 0) {
		printf("Write - Wrong data buffer to write!\n");
		return -1;
	}

	int ret = write(m_fd, buffer, bufferLength);
	return ret;
}

int uart_write_wrap( unsigned char *buf, int len )
{
	{
		int i;
		time_t timeStamp;
		time (&timeStamp);

		printf("%s  -> Tx %d bytes: ", asctime(gmtime(&timeStamp)), len);
		for (i = 0; i < len; i++) {
			printf("%02x ", buf[i]);
		}

		printf("\r\n");
	}

	return uart_write( buf, len );
}

int uart_init( int portId )
{
	pthread_t uart_tid,ctrl_tid, longtask_tid;
	char buffer[64];
		
	sprintf(buffer, "/dev/ttyS%d", portId);
	
	if( FALSE == uart_open( buffer ) )
	{
		printf( " open \"%s\" failed\r\n", buffer );
		return -1;
	}
	else
	{
		printf( " open \"%s\" successful\r\n", buffer );
	}
	
	setSpeed( 9600 );
	
	setParity(8, 'N', 1);

	return 0;
}

