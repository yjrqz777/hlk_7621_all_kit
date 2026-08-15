#ifndef _H_HLINK_TIMER_
#define _H_HLINK_TIMER_

#define timercmp(a, b, CMP)                                                  \
  (((a)->tv_sec == (b)->tv_sec) ?                                             \
   ((a)->tv_usec CMP (b)->tv_usec) :                                          \
   ((a)->tv_sec CMP (b)->tv_sec))

#define timersub(a, b, result)                                               \
do {                                                                        \
	(result)->tv_sec = (a)->tv_sec - (b)->tv_sec;                             \
	(result)->tv_usec = (a)->tv_usec - (b)->tv_usec;                          \
	if ((result)->tv_usec < 0) {                                              \
		--(result)->tv_sec;                                                     \
		(result)->tv_usec += 1000000;                                           \
	}                                                                         \
} while (0)

//大于等于base时间 返回0 否则返回 -1		基准时间是ms 超时返回0 为超时返回 -1
static inline int hilink_timerout(struct timeval *last, struct timeval *current, struct timeval *timeout)
{
	struct timeval tm;

	timersub(current, last, &tm);
	
	if (timercmp(&tm, timeout, >=)) {
		return 0;
	}
	
	return -1;
}

#endif	//_H_HLINK_TIMER_

