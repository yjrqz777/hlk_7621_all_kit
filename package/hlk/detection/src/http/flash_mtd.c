#include <stdio.h>             
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <syslog.h>
#include <unistd.h>
#include "mtd-abi.h"

#define NUM_INFO 5
#define MAX_READ_CNT 0x10000

struct mtd_info {
	char dev[8];
	int size;
	int erasesize;
	char name[12];
} info[NUM_INFO];

int total_sz;

int flash_init_info(void)
{
	FILE *fp;
	char line[128];
	int i, sz, esz, nm[12];

	memset(info, 0, sizeof(info));
	
	if ( (fp = fopen("/proc/mtd", "r")) != NULL) {
		fgets(line, sizeof(line), fp); //skip the 1st line
		while (fgets(line, sizeof(line), fp)) {
			if (sscanf(line, "mtd%d: %x %x \"%s\"", &i, &sz, &esz,
						nm)) {
				if (i >= NUM_INFO) {
					syslog(LOG_DEBUG, "Openwrt Mtd Info Is 7 But Only 5\n");
					break;
				} else {
					sprintf(info[i].dev, "mtd%d", i);
					info[i].size = sz;
					info[i].erasesize = esz;
					nm[strlen((char *)nm)-2] = '\0'; //FIXME: sscanf
					sprintf(info[i].name, "%s", nm);
				}
			}
		}
		fclose(fp);
	} else {
		syslog(LOG_DEBUG, "failed to open /proc/mtd\n");
		return -1;
	}

	total_sz = 0;
	for (i = 0; i < NUM_INFO+1; i++) {
		total_sz += info[i].size;
	}
	syslog(LOG_DEBUG, "Flash Size Totle :%x\n", total_sz);

	return 0;
}

int mtd_open(int num, int flags)
{
	char dev[10];
	snprintf(dev, sizeof(dev), "/dev/mtd%d", num);
	return open(dev, flags);
}

int flash_read(int offset, int count)
{
	int i, o, off, cnt, addr, fd, len;
	unsigned char *buf, *p;

	buf = (unsigned char *)malloc(count);
	if (buf == NULL) {
		syslog(LOG_DEBUG, "fail to alloc memory for %d bytes\n", count);
		return -1;
	}
	p = buf;
	cnt = count;
	off = offset;

	for (i = 0, addr = 0; i < NUM_INFO; i++) {
		if (addr <= off && off < addr + info[i].size) {
			o = off - addr;
			fd = mtd_open(i, O_RDONLY | O_SYNC);
			if (fd < 0) {
				syslog(LOG_DEBUG, "failed to open mtd%d\n", i);
				free(buf);
				return -1;
			}
			lseek(fd, o, SEEK_SET);
			len = ((o + cnt) < info[i].size)? cnt : (info[i].size - o);
			read(fd, p, len);
			close(fd);
			cnt -= len;
			if (cnt == 0)
				break;
			off += len;
			p += len;
		}
		addr += info[i].size;
	}
	
	free(buf);
	return 0;
}

unsigned char* flash_read2(int offset, int count)
{
	int i, o, off, cnt, addr, fd, len;
	unsigned char *buf, *p;

	buf = (unsigned char *)malloc(count);
	if (buf == NULL) {
		syslog(LOG_DEBUG, "fail to alloc memory for %d bytes\n", count);
		return 0;
	}
	p = buf;
	cnt = count;
	off = offset;

	for (i = 0, addr = 0; i < NUM_INFO; i++) {
		
		if (addr <= off && off < addr + info[i].size) {
			o = off - addr;
			fd = mtd_open(i, O_RDONLY | O_SYNC);
			if (fd < 0) {
				syslog(LOG_DEBUG, "failed to open mtd%d\n", i);
				free(buf);
				return 0;
			}
			lseek(fd, o, SEEK_SET);
			len = ((o + cnt) < info[i].size)? cnt : (info[i].size - o);
			read(fd, p, len);
			close(fd);
			cnt -= len;
			if (cnt == 0)
				break;
			off += len;
			p += len;
		}
		addr += info[i].size;
	}
	return (unsigned char *)buf;
}

int flash_write(int offset, int value)
{
	int i, o, fd, off, addr, sz;
	unsigned char *buf;
	struct erase_info_user ei;

	off = offset;

	for (i = 0, addr = 0; i < NUM_INFO; i++) {
		if (addr <= off && off < addr + info[i].size) {
			sz = info[i].erasesize;
			buf = (unsigned char *)malloc(sz);
			if (buf == NULL) {
				syslog(LOG_DEBUG, "failed to alloc memory for %d bytes\n", sz);
				return -1;
			}
			fd = mtd_open(i, O_RDWR | O_SYNC);
			if (fd < 0) {
				syslog(LOG_DEBUG, "failed to open mtd%d\n", i);
				free(buf);
				return -1;
			}
			off -= addr;
			o = (off / sz) * sz;
			lseek(fd, o, SEEK_SET);
			//backup
			if (read(fd, buf, sz) != sz) {
				syslog(LOG_DEBUG, "failed to read %d bytes from mtd%d\n", sz, i);
				free(buf);
				close(fd);
				return -1;
			}
			//erase
			ei.start = o;
			ei.length = sz;
			if (ioctl(fd, MEMERASE, &ei) < 0) {
				syslog(LOG_DEBUG, "failed to erase mtd%d\n", i);
				free(buf);
				close(fd);
				return -1;
			}
			//write
			lseek(fd, o, SEEK_SET);
			*(buf + (off - o)) = (unsigned char)value;
			if (write(fd, buf, sz) == -1) {
				syslog(LOG_DEBUG, "failed to write mtd%d\n", i);
				free(buf);
				close(fd);
				return -1;
			}
			free(buf);
			close(fd);
			break;
		}
		addr += info[i].size;
	}
	
	return 0;
}

int flash_erase(int start, int end)
{
	int i, addr, fd;
	struct erase_info_user ei;

	for (i = 0, addr = 0; i < NUM_INFO; i++) {
		if (addr <= start && start < addr + info[i].size) {
			if (end < start || end >= addr + info[i].size) {
				syslog(LOG_DEBUG, "not support\n");
				return -1;
			}
			fd = mtd_open(i, O_RDWR | O_SYNC);
			if (fd < 0) {
				fprintf(stderr, "failed to open mtd%d\n", i);
				return -1;
			}
			ei.start = start - addr;
			ei.length = end - start + 1;
			if (ioctl(fd, MEMERASE, &ei) < 0) {
				syslog(LOG_DEBUG, "failed to erase mtd%d\n", i);
				close(fd);
				return -1;
			}
			close(fd);
			break;
		}
		addr += info[i].size;
	}
	return 0;
}

