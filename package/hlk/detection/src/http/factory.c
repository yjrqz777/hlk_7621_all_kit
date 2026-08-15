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
#include<netinet/tcp.h>

#include <netdb.h>
#include <net/if.h>
#include <arpa/inet.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <sys/prctl.h>
#include <sys/file.h>

#include "cJSON.h"
#include "led.h"
#include "hilink.h"
#include "http_server.h"
#include "common.h"
#include "hlk_timer.h"
#include <setjmp.h>
#include "hilink.h"
#include "ping.h"

#define MAC_7621_NUM 2
#define MAC_7628_NUM 3

#define GMAC0_OFFSET    0xE000
#define GMAC2_OFFSET    0xE006

#define HLK_GET_FLASHID_HIGH  	0x188
#define HLK_GET_FLASHID_LOW  	0x189
#define HLK_GET_FLASHNAME   	0x18a
#define HLK_SET_FLASH4BYTE  	0x18b
#define HLK_SET_FLASH3BYTE 		0x18c
#define HLK_CLOSE_ALIVE_TIMER	0x18d
#define HLK_GET_CHIPID1			0x18e
#define HLK_GET_CHIPID2			0x18f


#define MT7628_CHIPID_OFFSET 				0x0
#define MT7628_MAC1_OFFSET   				0x4
#define MT7628_MAC2_OFFSET   				0x28
#define MT7628_MAC3_OFFSET   				0x2E
#define MT7628_NIC0_OFFSET					0x34
#define MT7628_NIC1_OFFSET					0x36
#define MT7628_COUNTRYREGIONCODE_OFFSET		0x39
#define MT7628_LEDMODE_OFFSET				0x3B
#define MT7628_NIC2_OFFSET					0x42
#define MT7628_RSSIOFFSET_OFFSET			0x46
#define MT7628_PWDELTA_OFFSET				0x50
#define MT7628_TEMPCALI_OFFSET				0x55
#define MT7628_TX0PWOFF_OFFSET				0x56
#define MT7628_TX0TARGETPW_OFFSET			0x58
#define MT7628_TX0PWLWCH_OFFSET				0x59
#define MT7628_TX1PWOFF_OFFSET				0x5C
#define MT7628_TX1TARGETPW_OFFSET			0x5E
#define MT7628_TX1PWLWCH_OFFSET				0x5F
#define MT7628_TXRATEPWCONF_OFFSET			0xA0
#define MT7628_SETPNUM_OFFSET				0xC6
#define MT7628_FREQOFF_OFFSET				0xF4

#define MT7621_CHIPID_OFFSET				0x0
#define MT7621_MAC1_OFFSET	GMAC0_OFFSET	
#define MT7621_MAC2_OFFSET	GMAC2_OFFSET	

struct mt_flash_data {
	char name[32];
	int offset;
	int len;
};

struct chip_info {
	char		*name;
	unsigned char		id;
	unsigned int		jedec_id;
	unsigned long	sector_size;
	unsigned int	n_sectors;
	char		addr4b;
};

char chipname[8];

static struct chip_info chips_data [] = {
	/* REVISIT: fill in JEDEC ids, for parts that have them */
	{ "AT25DF321",          0x1f, 0x47000000, 64 * 1024, 64,  0 },
	{ "AT26DF161",          0x1f, 0x46000000, 64 * 1024, 32,  0 },
	{ "FL016AIF",           0x01, 0x02140000, 64 * 1024, 32,  0 },
	{ "FL064AIF",           0x01, 0x02160000, 64 * 1024, 128, 0 },
	{ "MX25L1605D",         0xc2, 0x2015c220, 64 * 1024, 32,  0 },//MX25L1606E
	{ "MX25L3205D",         0xc2, 0x2016c220, 64 * 1024, 64,  0 },//MX25L3233F
	{ "MX25L6405D",         0xc2, 0x2017c220, 64 * 1024, 128, 0 },//MX25L6433F
	{ "MX25L12805D",        0xc2, 0x2018c220, 64 * 1024, 256, 0 },//MX25L12835F
	{ "MX25L25635E",        0xc2, 0x2019c220, 64 * 1024, 512, 1 },//MX25L25635F
	{ "MX25L51245G",        0xc2, 0x201ac220, 64 * 1024, 1024, 1 },
	{ "S25FL256S",          0x01, 0x02194D01, 64 * 1024, 512, 1 },
	{ "S25FL128P",          0x01, 0x20180301, 64 * 1024, 256, 0 },
	{ "S25FL129P",          0x01, 0x20184D01, 64 * 1024, 256, 0 },
	{ "S25FL164K",          0x01, 0x40170140, 64 * 1024, 128, 0 },
	{ "S25FL132K",          0x01, 0x40160140, 64 * 1024, 64,  0 },
	{ "S25FL032P",          0x01, 0x02154D00, 64 * 1024, 64,  0 },
	{ "S25FL064P",          0x01, 0x02164D00, 64 * 1024, 128, 0 },
	{ "S25FL116K",          0x01, 0x40150140, 64 * 1024, 32,  0 },
	{ "F25L64QA",           0x8c, 0x41170000, 64 * 1024, 128, 0 }, //ESMT
	{ "F25L32QA",           0x8c, 0x41168c41, 64 * 1024, 64,  0 }, //ESMT
	{ "EN25F16",            0x1c, 0x31151c31, 64 * 1024, 32,  0 },
	{ "EN25Q32B",           0x1c, 0x30161c30, 64 * 1024, 64,  0 },
	{ "EN25F32",            0x1c, 0x31161c31, 64 * 1024, 64,  0 },
	{ "EN25F64",            0x1c, 0x20171c20, 64 * 1024, 128, 0 },  // EN25P64
	{ "EN25Q64",            0x1c, 0x30171c30, 64 * 1024, 128, 0 },
	{ "W25Q32BV",           0xef, 0x40160000, 64 * 1024, 64,  0 },//W25Q32FV
	{ "W25X32VS",           0xef, 0x30160000, 64 * 1024, 64,  0 },
	{ "W25Q64BV",           0xef, 0x40170000, 64 * 1024, 128, 0 }, //S25FL064K //W25Q64FV
	{ "W25Q128BV",          0xef, 0x40180000, 64 * 1024, 256, 0 },//W25Q128FV
	{ "W25Q256FV",          0xef, 0x40190000, 64 * 1024, 512, 1 },
	{ "N25Q032A13ESE40F",   0x20, 0xba161000, 64 * 1024, 64,  0 },
	{ "N25Q064A13ESE40F",   0x20, 0xba171000, 64 * 1024, 128, 0 },
	{ "N25Q128A13ESE40F",   0x20, 0xba181000, 64 * 1024, 256, 0 },
	{ "N25Q256A",       	0x20, 0xba191000, 64 * 1024, 512, 1 },
	{ "MT25QL512AB",    	0x20, 0xba201044, 64 * 1024, 1024, 1 },
	{ "GD25Q32B",           0xC8, 0x40160000, 64 * 1024, 64,  0 },
	{ "GD25Q64B",           0xC8, 0x40170000, 64 * 1024, 128, 0 },
	{ "GD25Q128C",          0xC8, 0x40180000, 64 * 1024, 256, 0 },

};


struct mt_flash_data factory_data_7628[] = 
{
	{"ChipId", 					MT7628_CHIPID_OFFSET,				2},
	{"Mac1", 					MT7628_MAC1_OFFSET,					6},
	{"Mac2",					MT7628_MAC2_OFFSET, 				6},
	{"Mac3",					MT7628_MAC3_OFFSET, 				6},
	{"NIC0",					MT7628_NIC0_OFFSET, 				2},
	{"NIC1",					MT7628_NIC1_OFFSET, 				2},
	{"CountryRegionCode",		MT7628_COUNTRYREGIONCODE_OFFSET, 	1},
	{"LedMode",					MT7628_LEDMODE_OFFSET,				1},
	{"NIC2", 					MT7628_NIC2_OFFSET,					2},
	{"RSSIOffset",				MT7628_RSSIOFFSET_OFFSET, 			2},
	{"PWDelta",					MT7628_PWDELTA_OFFSET,				1},
	{"TempSensorCalibration", 	MT7628_TEMPCALI_OFFSET,				1},
	{"Tx0PowerOffset",			MT7628_TX0PWOFF_OFFSET, 			2},
	{"Tx0TargetPower",			MT7628_TX0TARGETPW_OFFSET, 			1},
	{"Tx0PowerLMHChannel",		MT7628_TX0PWLWCH_OFFSET,			3},
	
	{"Tx1PowerOffset",			MT7628_TX1PWOFF_OFFSET,				2},
	{"Tx1TargetPower",			MT7628_TX1TARGETPW_OFFSET,			1},
	{"Tx1PowerLMHChannel",		MT7628_TX1PWLWCH_OFFSET,			3},
	{"TxRatePowerConfig",		MT7628_TXRATEPWCONF_OFFSET,			14},
	
	{"StepNum",					MT7628_SETPNUM_OFFSET,				17},
	{"FrequencyOffset", 		MT7628_FREQOFF_OFFSET,				3},
};

struct mt_flash_data factory_data_7621[] = 
{
	//{"ChipId", 					MT7621_CHIPID_OFFSET,				2},
	{"Mac1", 					MT7621_MAC1_OFFSET,					6},
	{"Mac2",					MT7621_MAC2_OFFSET, 				6},
};


int factory_get_flashid(char *flashid)
{
	int fd;
	int ret = 0;
	unsigned long high, low;
	unsigned long long flashId;
	
	fd = open(GPIO_DEV, O_RDONLY);
	if (fd < 0) {
		return -1;
	}
	
	ret = ioctl(fd, HLK_GET_FLASHID_HIGH, &high);
	if (ret < 0) {
		ret = -1;
	}
	ret = ioctl(fd, HLK_GET_FLASHID_LOW, &low);
	if (ret < 0) {
		ret = -1;
	}

	*(unsigned long long *)flashid = ((unsigned long long)high<<32)+(unsigned long long)low;

	printf("ioctl ret :%d Flash Id:%llx\n", ret, *(unsigned long long *)flashid);

	close(fd);
	return ret;
}

int factory_get_flashname(char **flashName)
{
	int fd;
	int ret = 0;
	unsigned long nameid;
	
	fd = open(GPIO_DEV, O_RDONLY);
	if (fd < 0) {
		return -1;
	}
	
	ret = ioctl(fd, HLK_GET_FLASHNAME, &nameid);
	if (ret < 0) {
		ret = -1;
	}

	if (nameid < sizeof(chips_data)/sizeof(struct chip_info)) {
		*flashName = strdup(chips_data[nameid].name);
	} else {
		*flashName = strdup("unknownFlash");
	}

	close(fd);
	return ret;
}

int factory_get_chipid(char *chipid)
{
}

void bytetostr(char *array, char *str, int len)
{
	int i;
	char tmp[64] = {0};

	for (i = 0; i < len; i++) {
		
		sprintf(tmp, "%02x", (unsigned char)array[i]);
		if (0 == i)
			strcpy(str, tmp);
		else
			strcat(str, tmp);
		
		memset(tmp, 0, 8);
	}

	return;
}

char *facory_get_data(void)
{
	int ret;
	char flashid[8];
	char *chipid;
	char *mac1;
	char *mac2;
	char *mac3;
	char *nic0;
	char *nic1;
	char *cr_code;
	char *ledmode;
	char *nic2;
	char *rssi_offset;
	char *pw_delta;
	char *tsc;
	char *tx0_pw_off;
	char *tx0_target_pw;
	char *tx0_pw_lmh_ch;
	char *tx1_pw_off;
	char *tx1_target_pw;
	char *tx1_pw_lmh_ch;
	char *txrate_pw_config;
	char *extra_lna;
	char *step_num;
	char *freq_off;
	char version[32];
	char json_tmp_str[1024];
	char *flashname;
	
	char *json_ptr = NULL;
	char *json_str = NULL;
	int cnt;
	struct mt_flash_data *factory_data_p;
	
	cJSON *json = cJSON_CreateObject();

	ret = factory_get_flashid(flashid);
	getversion(version, NULL);

	ret = factory_get_flashname(&flashname);
	
	memset(json_tmp_str, 0, 256);bytetostr(flashid, json_tmp_str, 8);cJSON_AddStringToObject(json, "FlashId", json_tmp_str);
	cJSON_AddStringToObject(json, "FlashName", flashname);
	cJSON_AddStringToObject(json, "FimwareVerSion", version);
	
	int i;
	int fd;
	char buf[32];
	
	fd = open("/dev/mtd3", O_RDONLY);
	if (fd <= 0) {
		cJSON_Delete(json);
		return NULL;
	}
	
	if (!strcmp(chipname, CHIP_7628_STR) || !strcmp(chipname, CHIP_7688_STR)) {
		factory_data_p = factory_data_7628;
		cnt = sizeof(factory_data_7628)/sizeof(struct mt_flash_data);
	} else {
		factory_data_p = factory_data_7621;
		cnt = sizeof(factory_data_7621)/sizeof(struct mt_flash_data);
	}
	for (i = 0; i < cnt; i++) {
		lseek(fd, 0, SEEK_SET);
		lseek(fd, factory_data_p[i].offset, SEEK_SET);
		
		read(fd, buf, factory_data_p[i].len);
	
		//二进制转字符串
		memset(json_tmp_str, 0, 256);bytetostr(buf, json_tmp_str, factory_data_p[i].len);
		
		cJSON_AddStringToObject(json, factory_data_p[i].name, json_tmp_str);
	}
	close(fd);

	json_ptr = cJSON_Print(json);
	if (json_ptr != NULL) {
		syslog(LOG_DEBUG, "JSON STR: %s\r\n", json_ptr);
	}
	
	cJSON_Delete(json);

	json_str = malloc(strlen(json_ptr)+strlen("\r\n")+1);
	strcpy(json_str, json_ptr);
	strcat(json_str, "\r\n");

	return json_str;
}

int SendToServer(char *key, char *str)
{
	cJSON *json = cJSON_CreateObject();
	
}

void hlk_get_chip_id(void)
{
	int fd;
	unsigned char id_1[4], id_2[4];
	
	fd = open(GPIO_DEV, O_RDONLY);
	if (fd < 0) {
		return;
	}
	
	ioctl(fd, HLK_GET_CHIPID1, &id_1);
	ioctl(fd, HLK_GET_CHIPID2, &id_2);
	
	close(fd);

	chipname[0] = id_1[0];
	chipname[1] = id_1[1];
	chipname[2] = id_1[2];
	chipname[3] = id_1[3];
	chipname[4] = id_2[0];
	chipname[5] = id_2[1];
	chipname[6] = '\0';
	syslog(LOG_DEBUG, "ChipName :%s", chipname);
	
	return;
}

int hlk_flash_mode_set(char *mode)
{
	int fd;
	unsigned long ret;
	
	fd = open(GPIO_DEV, O_RDONLY);
	if (fd < 0) {
		return -1;
	}
	
	if (0 == strcmp(mode, "4byte")) {
		ioctl(fd, HLK_SET_FLASH4BYTE, &ret);
	} else {
		ioctl(fd, HLK_SET_FLASH3BYTE, &ret);
	}
	
	close(fd);
	return ret;
}

void hlk_close_alive_timer(void)
{
	int fd;
	unsigned long ret;
	
	fd = open(GPIO_DEV, O_RDONLY);
	if (fd < 0) {
		return;
	}
	
	ioctl(fd, HLK_CLOSE_ALIVE_TIMER, &ret);
	
	close(fd);
	system("reg s 0; reg w 634 0x1000");
	return;
}

int hlk_mac_invalid(void)
{
	int i;
	unsigned char zero1[6] = {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF};
	unsigned char zero2[6] = {0x00,0x00,0x00,0x00,0x00,0x00};
	unsigned char *mac;
	int base = (0x40000+GMAC0_OFFSET);	//0x40000	/dev/mtd3 "Factory"分区

	for (i = 0; i < MAC_7621_NUM; i++) {
		if (i == 0)
			base = (0x40000+GMAC0_OFFSET);	//0x40000	/dev/mtd3 "Factory"分区
		else if (i == 1) {
			base = (0x40000+GMAC2_OFFSET);
		}
		mac = flash_read2(base, 6);
		
		syslog(LOG_DEBUG, "MAC0: %02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
		
		syslog(LOG_DEBUG, "memcmp(mac, zero1, 6) RETURN:%d", (memcmp(mac, zero1, 6) == 0));
		syslog(LOG_DEBUG, "(mac[0] & 0x1) return :%d", (mac[0] & 0x1));
		syslog(LOG_DEBUG, "(memcmp(mac, zero2, 6) == 0) return :%d", (memcmp(mac, zero2, 6) == 0));
		//If reading mtd failed or mac0 is empty, generate a mac address
		if ( (memcmp(mac, zero1, 6) == 0)	|| 
			 (mac[0] & 0x1) 					|| 
			 (memcmp(mac, zero2, 6) == 0) ) {
			
			syslog(LOG_DEBUG, "Mac Is Invalid");
			return 1;
		}
	}
	
	return 0;
}

char *hlk_mac_request(void)
{
	char *json_ptr = NULL;
	char *json_str = NULL;
	
	cJSON *json = cJSON_CreateObject();
	cJSON_AddStringToObject(json, "GetMacAddr", "2");
	
	json_ptr = cJSON_Print(json);
	if (json_ptr != NULL)
		syslog(LOG_DEBUG, "JSON STR: %s\n", json_ptr);
	cJSON_Delete(json);

	json_str = malloc(strlen(json_ptr)+strlen("\r\n")+1);
	strcpy(json_str, json_ptr);
	strcat(json_str, "\r\n");

	return json_str;
}

int hlk_mac_set_7621(char *str)
{
	unsigned char *ptr;
	int ret = 0;
	unsigned char mac[6];
	char *config = NULL;
	char *save1 = NULL;
	char *entry = NULL;
	int base;	//0x40000	/dev/mtd3 "Factory"分区
	int i = 0;
	
	syslog(LOG_DEBUG, 
"Server Mac Set:%s", str);

	ptr = strdup(str);
	for (config = ptr; i < MAC_7621_NUM; config = NULL,i++) {
		entry = strtok_r(config, ";", &save1);
		if (entry == NULL) {
			break;
		}
		sscanf(entry, "%x:%x:%x:%x:%x:%x\r\n", &mac[0], &mac[1], &mac[2], &mac[3], &mac[4], &mac[5]);
		
		syslog(LOG_DEBUG, "Set Mac %02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);

		if (0 == i) {
			base = (0x40000+GMAC0_OFFSET);	//0x40000	/dev/mtd3 "Factory"分区
		} else if (1 == i) {
			base = (0x40000+GMAC2_OFFSET);	//0x40000	/dev/mtd3 "Factory"分区
		}
		
		ret += flash_write(base+0, mac[0]);
		ret += flash_write(base+1, mac[1]);
		ret += flash_write(base+2, mac[2]);
		ret += flash_write(base+3, mac[3]);
		ret += flash_write(base+4, mac[4]);
		ret += flash_write(base+5, mac[5]);
	}
	
	free(ptr);

	return ret;
}


int hlk_mac_set_7628(char *str)
{
	unsigned char *ptr;
	int ret = 0;
	unsigned char mac[6];
	char *config = NULL;
	char *save1 = NULL;
	char *entry = NULL;
	int base;	//0x40000	/dev/mtd3 "Factory"分区
	int i = 0;
	
	syslog(LOG_DEBUG, "Server Mac Set:%s", str);

	ptr = strdup(str);
	for (config = ptr; i < MAC_7628_NUM; config = NULL,i++) {
		entry = strtok_r(config, ";", &save1);
		if (entry == NULL) {
			break;
		}
		sscanf(entry, "%x:%x:%x:%x:%x:%x\r\n", &mac[0], &mac[1], &mac[2], &mac[3], &mac[4], &mac[5]);
		
		syslog(LOG_DEBUG, "Set Mac %02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);

		if (0 == i) {
			base = (0x40000+MT7628_MAC1_OFFSET);	//0x40000	/dev/mtd3 "Factory"分区
		} else if (1 == i) {
			base = (0x40000+MT7628_MAC2_OFFSET);	//0x40000	/dev/mtd3 "Factory"分区
		} else if (2 == i) {
			base = (0x40000+MT7628_MAC3_OFFSET);	//0x40000	/dev/mtd3 "Factory"分区
		}
		
		ret += flash_write(base+0, mac[0]);
		ret += flash_write(base+1, mac[1]);
		ret += flash_write(base+2, mac[2]);
		ret += flash_write(base+3, mac[3]);
		ret += flash_write(base+4, mac[4]);
		ret += flash_write(base+5, mac[5]);
	}
	
	free(ptr);

	return ret;
}

#define HLK_FIRMWARE_MD5_BIN "/tmp/firmware.bin"
int hlk_calc_md5(unsigned long check_length, char *origin_md5)
{
	int ret = 0;
	char cmd[256] = {0};
	struct stat stat;
	char md5[64] = {0};

	sprintf(&cmd[0], "dd if=/dev/mtd4 of=%s bs=64k count=%d", HLK_FIRMWARE_MD5_BIN, check_length);
	syslog(LOG_DEBUG, "command:%s", cmd);
	system(cmd);
	
	lstat(HLK_FIRMWARE_MD5_BIN, &stat);
	syslog(LOG_DEBUG ,"MD5 File Size:%lx ", stat.st_size);
	
	do {
		firmware_calc_md5(md5, HLK_FIRMWARE_MD5_BIN);
		syslog(LOG_DEBUG, "Md5 Size:%d - %s EndStr:%d", strlen(md5), md5, (unsigned char)md5[strlen(md5)-1]);
		
		if (strlen(md5) == 33) {
			md5[strlen(md5)-1] = '\0';
			break;
		}
		md5[0] = '\0';
	} while (1);	//防止获取MD5失败， 不可能获取不到MD5得
	
	if (strcmp(md5, origin_md5)) {
		syslog(LOG_DEBUG, "md5 Fail calc md5:%s md5 len:%d origin md5 len:%d", md5, strlen(md5), strlen(origin_md5));
		ret = -1;
	}

	return ret;
}

void hlk_firmware_check(char *recvstr, char **json_str)
{
	//检查长度 + md5
	int i = 0;
	int ret = 1;
	char *endptr;
	char *origin_md5 = NULL;
	unsigned char *ptr;
	char *config = NULL;
	char *save1 = NULL;
	char *entry = NULL;
	unsigned long length = 0;
	char *json_ptr = NULL;
	cJSON *result = cJSON_CreateObject();
	char *tmp_ptr;
	
	tmp_ptr = strrchr(recvstr, '\r');
	if (tmp_ptr != NULL) {
		*tmp_ptr = '\0';
	} 
	tmp_ptr = strrchr(recvstr, '\n');
	if (tmp_ptr != NULL) {
		*tmp_ptr = '\0';
	}
	
	ptr = strdup(recvstr);
	syslog(LOG_DEBUG, "check str:%s", ptr);
	
	for (config = ptr; ; config = NULL,i++) {
		entry = strtok_r(config, ";", &save1);
		if (entry == NULL) {
			break;
		}
		
		if (0 == i) {
			// 检查长度
			syslog(LOG_DEBUG, "length parse :%s", entry);
			length = strtol(entry, &endptr, 10);
			if (endptr == entry) {
				length = 0;
				break;
			}
			if (*endptr != '\0') {
				length = 0;
				break;
			}
			syslog(LOG_DEBUG, "Get Md5 Check Length :%d", length);
		} else if (1 == i ) {
			//MD5 str
			syslog(LOG_DEBUG, "md5 parse :%s", entry);
			origin_md5 = strdup(entry);
			syslog(LOG_DEBUG, "Get Md5 :%s len:%d last char:%d", origin_md5, strlen(origin_md5), (unsigned char)origin_md5[strlen(origin_md5)]);
		}
	}

	if (length != 0) {
		syslog(LOG_DEBUG, "Check Length:%d origin md5:%s", length, origin_md5);
		ret = hlk_calc_md5(length, origin_md5);
	}

		//{"hlkcheckres":0}
	if (0 == ret) {
		cJSON_AddStringToObject(result, FIRMWARE_CHECK_MD5_KEY, "True");
	} else {
		//参数错误
		cJSON_AddStringToObject(result, FIRMWARE_CHECK_MD5_KEY, "False");
	}
	
	json_ptr = cJSON_Print(result);
	cJSON_Delete(result);

	*json_str = malloc(strlen(json_ptr)+strlen("\r\n")+1);
	strcpy(*json_str, json_ptr);
	strcat(*json_str, "\r\n");

	syslog(LOG_DEBUG, "return json:%s", *json_str);

	if (ptr)
		free(ptr);
	if (origin_md5)
		free(origin_md5);

	return;
}


#define CMD_HLK_SERVER_RECV_FACTORY_OK 		"RecvFactoryInfoOk"
#define CMD_HLK_SERVER_RECV_UPDATE_FIRMWARE "UpdateFirmware:"
#define CMD_HLK_SERVER_RECV_SET_FLASH_MODE 	"SetFlashMode"
#define CMD_HLK_SERVER_RECV_UPDATE_OK 		"FirmwareUpdateOk"

#define CMD_HLK_SERVER_RECV_FACTORY_FAIL	"FactoryInfoFail"
#define CMD_HLK_SERVER_SET_MAC				"SetMacAddr:"
#define CMD_HLK_FIRMWARE_CHECK				"hlkcheck:"

int update_process = 0; 		//是否在升级	如果断开重连， 需要知道上次的状态
int recv_factory_info_flag = 0;
int g_update_ok = 0;

extern int hlk_factory_update(char *recv_buf, char **json_str);
int factory_proc(void)
{
	int rc;
	int sock;
	struct sockaddr_in server;
	char *send_buf = NULL;
	char recv_buf[256];
	char mac[MAC_ADDR_LENGTH];
	char ip[IP_ADDR_LENGTH];
	char bip[IP_ADDR_LENGTH];
	char *ptr;
	ssize_t r_s;
	int max_sock;
	fd_set read_set, write_set;
	struct timeval select_timeout;
	
	sock = socket(AF_INET, SOCK_STREAM, 0);
	if(sock < 0) {	
		debug_log(DEBUG_ERROR, "create socket fail.\n");
		return -1;
	}	

	
	bzero(&server, sizeof(server) );
	server.sin_family = AF_INET;
	inet_aton(factory_server, &server.sin_addr);
	server.sin_port = htons(999);

	rc = connect(sock, (struct sockaddr *)&server, sizeof(server));
	if (rc != 0) {
		close(sock);
		//debug_log(DEBUG_ERROR, "connect fail\n");
		return -1;
	}
	
	fcntl(sock, F_SETFL, O_NONBLOCK);
	hlk_close_alive_timer();
	led_ctrl_send_msg(NET_FIRMWARE_UPDATING, LED_PRI_UPDATE, LED_PRI_UPDATE);
	
	//上报Factory 数据
	int err = 0;
	int ret = 0;
	int no_write = 1;
	int update_factory_info = 1;	//上报MAC地址 校准信息
	unsigned long process_bar = 0;
	pthread_t update_tid;
	char *json_res = NULL;
	int len;
	struct tcp_info info;
	int has_mac = 0;
	while (1) {
		FD_ZERO(&read_set);
		FD_ZERO(&write_set);

		if (update_factory_info || update_process) {//需要上报信息 或者 正在升级中 需要上报进度才 监听 写套接字
			
			FD_SET(sock, &write_set);
			max_sock = sock;
		} else {
			FD_SET(sock, &read_set);
			max_sock = sock;
		}

		select_timeout.tv_sec = 300;
		select_timeout.tv_usec = 0;
			
		err = select(max_sock+1, &read_set, &write_set, NULL, &select_timeout);
		if (err < 0) {
			syslog(LOG_DEBUG, "Select Return -1");
			break;
		}
		
		if (err == 0) {	//timeout
			syslog(LOG_DEBUG, "Select Timeout");
			break;
		}
		
		if (update_factory_info || update_process) {	//上报出厂信息

			if (FD_ISSET(sock, &write_set)) {
				if (update_factory_info) {	//上报出厂信息
					len = sizeof(info);
					r_s = getsockopt(sock, IPPROTO_TCP, TCP_INFO, &info, (socklen_t *)&len);
					if (info.tcpi_state != 1) {
						syslog(LOG_DEBUG, "Tcp state Invalid:%d\n", info.tcpi_state);
						break;
					}

					if (!strcmp(chipname, CHIP_7621_STR)) {
						if (hlk_mac_invalid()) {
							has_mac = 0;
						} else {
							has_mac = 1;
						}
					} else {
						has_mac = 1;	//MT7628/7688 默认出厂校准后带MAC地址
										//如果客户需要 烧录自己的MAC 需要在这个地方 置位
					}

					if (has_mac) {
						syslog(LOG_DEBUG, "Get Factory Data");
						json_res = facory_get_data();
					} else {
						json_res = hlk_mac_request();
					}
					
					if (json_res != NULL) {
						r_s = hlk_write(sock, json_res, strlen(json_res));
						if (r_s < 0) {
							syslog(LOG_DEBUG, "Write1 To Socket Fail");
							break;
						}
						syslog(LOG_DEBUG, " SendTo Server Factory Info. Len:%d", strlen(json_res));
						free(json_res); json_res = NULL;
						update_factory_info = 0;
					} 
					continue;
				} else if (update_process) {
					
					/*
					enum
					{
					  TCP_ESTABLISHED = 1,
					  TCP_SYN_SENT,
					  TCP_SYN_RECV,
					  TCP_FIN_WAIT1,
					  TCP_FIN_WAIT2,
					  TCP_TIME_WAIT,
					  TCP_CLOSE,
					  TCP_CLOSE_WAIT,
					  TCP_LAST_ACK,
					  TCP_LISTEN,
					  TCP_CLOSING	
					};
					*/
					len = sizeof(info);
					r_s = getsockopt(sock, IPPROTO_TCP, TCP_INFO, &info, (socklen_t *)&len);
					if (info.tcpi_state != 1) {
						syslog(LOG_DEBUG, "Tcp state Invalid:%d\n", info.tcpi_state);
						break;
					}
					
					r_s = update_process_get(&json_res);
					if (r_s != 0) {
						update_process = 0;
					}
					
					ret = hlk_write(sock, json_res, strlen(json_res)+1);
					if (ret < 0) {
						syslog(LOG_DEBUG, "Write2 To Socket Fail");
						break;
					}
				
					struct timeval timeout;
					do {
						timeout.tv_sec = 1;
						timeout.tv_usec = 0;
						
						select(0, NULL, NULL, NULL, &timeout);
						if (r_s == -2) {
							syslog(LOG_DEBUG ,"HardWare Error.\n");
							led_ctrl_send_msg(NET_FIRMWARE_UPDATE_FAIL, LED_PRI_UPDATE, LED_PRI_HTTPSERVER);
							#if 0
							if (sock > 0) {
								
								close(sock); 
								sock = -1;
								led_ctrl_send_msg(NET_FIRMWARE_UPDATE_FAIL, LED_PRI_UPDATE, LED_PRI_HTTPSERVER);
							}
							#endif
							ret = hlk_write(sock, json_res, strlen(json_res)+1);
						}
					} while (r_s == -2);
					free(json_res); json_res = NULL;
				}
			}
		}
		
		if (FD_ISSET(sock, &read_set)) {
			len = sizeof(info);
			r_s = getsockopt(sock, IPPROTO_TCP, TCP_INFO, &info, (socklen_t *)&len);
			if (info.tcpi_state != 1) {
				syslog(LOG_DEBUG, "Tcp state Invalid:%d\n", info.tcpi_state);
				break;
			}
			r_s = hlk_read(sock, recv_buf);	//等待服务器 指令
			//r_s = hlk_read_termin(sock ,recv_buf, "\r\n");
			if (r_s < 0) {
				syslog(LOG_DEBUG, "Recv failed.\n");
				break;
			} else if (r_s == 0) {
				syslog(LOG_DEBUG, "Connection Closed .\n");
				break;
			}
			recv_buf[r_s] = '\0';
			syslog(LOG_DEBUG, "Recv Str:%s", recv_buf);
			
			if (strstr(recv_buf, CMD_HLK_SERVER_RECV_FACTORY_OK) != NULL) {
				//点灯
				syslog(LOG_DEBUG, "Recv Success. %s\n", recv_buf);
			} else if (strstr(recv_buf, CMD_HLK_SERVER_RECV_UPDATE_FIRMWARE)) {

				r_s = hlk_factory_update(recv_buf, &json_res);
				if (r_s != 0) {
					continue;
				} else {
					update_process = 1;
				}
				hlk_write(sock, json_res, strlen(json_res)+1);
				free(json_res); json_res = NULL;
			} else if (strstr(recv_buf, CMD_HLK_SERVER_RECV_SET_FLASH_MODE)) {
				
				if (strstr(recv_buf, "4byte")) {
					syslog(LOG_DEBUG, "Set Flash To 4byte mode");
					r_s = hlk_flash_mode_set("4byte");
				} else if (strstr(recv_buf, "3byte")) {
					syslog(LOG_DEBUG, "Set Flash To 3byte mode");
					r_s = hlk_flash_mode_set("3byte");
				}
			} else if (strstr(recv_buf, CMD_HLK_SERVER_RECV_UPDATE_OK)) {
				syslog(LOG_DEBUG, "Update Ok And DisConnect To Server");
				//清除factory_server 干掉 ping线程
				g_update_ok = 1;
				ping_thread_run = 0;
				led_ctrl_send_msg(NET_FIRMWARE_UPDATE_SUCCESS, LED_PRI_UPDATE, LED_PRI_HTTPSERVER);
				break;
			} else if (strstr(recv_buf, CMD_HLK_SERVER_RECV_FACTORY_FAIL)) {
				g_update_ok = 1;
				ping_thread_run = 0;
				led_ctrl_send_msg(NET_FIRMWARE_UPDATE_FAIL, LED_PRI_UPDATE, LED_PRI_HTTPSERVER);
				break;
			} else if (strstr(recv_buf, CMD_HLK_SERVER_SET_MAC)) {
				if (!strcmp(chipname, CHIP_7621_STR)) {
					hlk_mac_set_7621(recv_buf+strlen(CMD_HLK_SERVER_SET_MAC));
				} else {
					hlk_mac_set_7628(recv_buf+strlen(CMD_HLK_SERVER_SET_MAC));
				}
				ping_thread_run = 0;
				break;
			} else if (strstr(recv_buf, CMD_HLK_FIRMWARE_CHECK)) {
				hlk_firmware_check(recv_buf+strlen(CMD_HLK_FIRMWARE_CHECK), &json_res);
				hlk_write(sock, json_res, strlen(json_res)+1);
				free(json_res); json_res = NULL;
			}

			syslog(LOG_DEBUG, "Recv data len :%d\n", r_s);
		}
	}

	if (sock > 0) {
		close(sock); 
		sock = -1;
	}

	if (factory_server != NULL)
		syslog(LOG_DEBUG, " Server:%s DisConnect", factory_server);
	
	return 0;
}



