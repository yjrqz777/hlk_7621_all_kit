
#define RALINK_SYSCTL_BASE 0x0

//设置寄存器
#define RALINK_REG() \
do {\
	\
} while (0)


#define udelay usleep

int gpio_list_num;


int gpio_list[] = {
	0,1,2,3,		//I2S
	4,5,			//I2C
	//6,				//SPI_CS1
	
	//7,8,9,10,		//SPI
	11,				//GPIO0
	//12,13,		//UART0
	
	14,15,16,17,	//SPIS P1
	18,				//PWM0		{
	19,				//PWM1		P2
	20,21,			//UART2		}
	
	22,23,24,25,	//P3		{
								//SD EMMC
	26,27,28,29,	//P4		}

	36,				//PERST
	37,				//REFCLK
	38,				//WDT
	39,40,41,42,43,	// P0~P4 LED
	44,				//WLED
	45,46			//UART1
};


int gpio_list_1[] = {
	0,1,2,3,		//I2S
	4,5,			//I2C
	6,				//SPI_CS1
	
	//7,8,9,		//SPI
	//10,		//SPI
	11,				//GPIO0
	//12,13,		//UART0
	
	//14,15,16,17,	//SPIS P1
	//18,				//PWM0		{
	//19,				//PWM1		P2
	//20,21,			//UART2		}
	
	//22,23,24,25,	//P3		{
								//SD EMMC
	//26,27,28,29,	//P4		}

	36,				//PERST
	37,				//REFCLK
	38,				//WDT
	39,40,41,42,43,	// P0~P4 LED
	44,				//WLED
	45,46			//UART1
};



//索引是GPIO
int HLK_GPIO_pin_list_0[] = {
	17, 18, 19, 20, 24, 25, 26, 27, 
	29, 28, 5, 30, -1, -1, 38, 39, 
	40, 41, 43, 42, 44, 45, 46, 47,
	48, 49, 51, 50, 52, 53, -1, -1,
	-1, -1, -1, -1,  7,  6,  8,  9,
	10, 11, 12, 13, 33, 15, 16
};

//做网口测试 所以 未做pin脚短路测试 只能测试23个引脚的GPIO口	SPI口 也不能作为测试口
int HLK_GPIO_pin_list[] = {
	17, 18, 19, 20, 24, 25, 26, -1, 
	-1, -1, -1, 30, -1, -1, -1, -1, 
	-1, -1, -1, -1, -1, -1, -1, -1,
	-1, -1, -1, -1, -1, -1, -1, -1,
	-1, -1, -1, -1,  7,  6,  8,  9,
	10, 11, 12, 13, 33, 15, 16
};

char g_joind_pin_buf[512];

void set_all_io_as_gpio_in_1(int test)
{
	u32 value;
	int i;

	//虚焊测试 会把网口设置为GPIO， pin脚短路测试用来做网口测试
	if (0 == test) {
		//寄存器 AGPIO
		RALINK_REG(RALINK_SYSCTL_BASE+0x3C) |= 0x001E0000;
	}
	
	//寄存器 GPIO1_MODE
	RALINK_REG(RALINK_SYSCTL_BASE+0x60)  = 0x55155455;	//添加SPI接口作为GPIO口
	//寄存器 GPIO2_MODE
	RALINK_REG(RALINK_SYSCTL_BASE+0x64)  = 0x05550555;

	//GPIO CTRL 0 0~31 控制方向	
	//GPIO CTRL 1 32~63 控制方向	
	for (i = 0; i < sizeof(gpio_list_1); i++) {
		if (gpio_list_1[i] <= 31)
			RALINK_REG(RALINK_SYSCTL_BASE+0x600) = RALINK_REG(RALINK_SYSCTL_BASE+0x600) & ~(1<<gpio_list_1[i]);
		else
			RALINK_REG(RALINK_SYSCTL_BASE+0x604) = RALINK_REG(RALINK_SYSCTL_BASE+0x604) & ~(1<<(gpio_list_1[i]-32));
	}

	//printf("GPIO1 MODE : %x\n", RALINK_REG(RALINK_SYSCTL_BASE+0x60));
	
	//printf("GPIO2 MODE : %x\n", RALINK_REG(RALINK_SYSCTL_BASE+0x64));
	//printf("AGPIO MODE : %x\n", RALINK_REG(RALINK_SYSCTL_BASE+0x3C));
	//printf("GPIO CTRL 0: %x\n", RALINK_REG(RALINK_SYSCTL_BASE+0x600));
	//printf("GPIO CTRL 1: %x\n", RALINK_REG(RALINK_SYSCTL_BASE+0x604));
	
	return;
}


void set_gpio_out(int gpio_num)
{
	if (gpio_num <= 31)
		RALINK_REG(RALINK_SYSCTL_BASE+0x600) |= 1<<gpio_num;
	else
		RALINK_REG(RALINK_SYSCTL_BASE+0x604) |= 1<<(gpio_num-32);

	return;
}

void set_gpio_low(int gpio_num)
{
	if (gpio_num <= 31) {
		RALINK_REG(RALINK_SYSCTL_BASE+0x620) &= ~(1<<gpio_num);
	} else {
		RALINK_REG(RALINK_SYSCTL_BASE+0x624) &= ~(1<<(gpio_num-32));		
	}
}

void set_gpio_high(int gpio_num)
{
	
	if (gpio_num <= 31) {
		RALINK_REG(RALINK_SYSCTL_BASE+0x630) |= 1<<gpio_num;
	} else {
		RALINK_REG(RALINK_SYSCTL_BASE+0x634) |= 1<<(gpio_num-32);
	}
}


void set_all_io_as_gpio_in(int test)
{
	u32 value;
	int i;

	//虚焊测试 会把网口设置为GPIO， pin脚短路测试用来做网口测试
	if (0 == test) {
		//寄存器 AGPIO
		RALINK_REG(RALINK_SYSCTL_BASE+0x3C) |= 0x001E0000;
	}
	
	//寄存器 GPIO1_MODE
	RALINK_REG(RALINK_SYSCTL_BASE+0x60)  = 0x55154455;
	//寄存器 GPIO2_MODE
	RALINK_REG(RALINK_SYSCTL_BASE+0x64)  = 0x05550555;

	//GPIO CTRL 0 0~31 控制方向	
	//GPIO CTRL 0 32~63 控制方向	
	for (i = 0; i < sizeof(gpio_list); i++) {
		if (gpio_list[i] <= 31)
			RALINK_REG(RALINK_SYSCTL_BASE+0x600) &= ~(1<<gpio_list[i]);
		else
			RALINK_REG(RALINK_SYSCTL_BASE+0x604) &= ~(1<<(gpio_list[i]-32));
	}

	printf("GPIO1 MODE : %x\n", RALINK_REG(RALINK_SYSCTL_BASE+0x60));
	
	printf("GPIO2 MODE : %x\n", RALINK_REG(RALINK_SYSCTL_BASE+0x64));
	printf("AGPIO MODE : %x\n", RALINK_REG(RALINK_SYSCTL_BASE+0x3C));
	
	return;
}


/*
	检查引脚是否短路到一起
	方法：
	遍历GPIO ，同时只存在一个OUTPUT, 其他GPIO 作为INPUT
	判断是否有GPIO跟随指定为OUTPUT得GPIO

	//GPIO 分为两个寄存器 需要把连个寄存器的值拼接在一起 然后再进行处理
*/
int do_pinshort_check(cmd_tbl_t *cmdtp, int flag, int argc, char *argv[])
{
	int i, j, k, count, m = 0;
	unsigned long gpio0_31, gpio32_63;
	unsigned long long val;

	unsigned long long gpio_all_high, gpio_all_low;
	char *joind_pin_buf = NULL;
	int joind_pin[64], joind_pin_flag = 0;

	//初始化 设置所有的GPIO作为 INPUT
	memset(g_joind_pin_buf, 0, sizeof(g_joind_pin_buf));
	memset(joind_pin, 0, sizeof(joind_pin));
	
	set_all_io_as_gpio_in_1(1);

	do {
		for (i = 0; i < sizeof(gpio_list_1)/sizeof(int); i++) {
			
			if (HLK_GPIO_pin_list[gpio_list_1[i]] == -1)	//不做检测得IO口 跳过
				continue;
			udelay (50000);
			set_gpio_out(gpio_list_1[i]);	//设置其中一个作为OUTPUT
			//printf("GPIO CTRL 0: %x\n", RALINK_REG(RALINK_SYSCTL_BASE+0x600));
			//printf("GPIO CTRL 1: %x\n", RALINK_REG(RALINK_SYSCTL_BASE+0x604));

			set_gpio_low(gpio_list_1[i]);
			udelay (50000);

			//去掉out本身
			gpio0_31  = RALINK_REG(RALINK_SYSCTL_BASE+0x620);
			//if (gpio_list_1[i] < 32)
			//	gpio0_31 &= ~(1<<gpio_list_1[i]);

			gpio32_63 = RALINK_REG(RALINK_SYSCTL_BASE+0x624);
			//if (gpio_list_1[i] > 32)
			//	gpio32_63 &= ~(1<<(gpio_list_1[i]-32) );

			//printf("GPIO %d LOW 0~31: %x 32~64: %x\n", gpio_list_1[i], RALINK_REG(RALINK_SYSCTL_BASE+0x620), RALINK_REG(RALINK_SYSCTL_BASE+0x624));
			
			gpio_all_low = (unsigned long long)gpio0_31|((unsigned long long)gpio32_63<<32);

			
			set_gpio_high(gpio_list_1[i]);
			udelay (10000);
			gpio0_31  = RALINK_REG(RALINK_SYSCTL_BASE+0x620);
			//if (gpio_list_1[i] < 32)
			//	gpio0_31 &= ~(1<<gpio_list_1[i]);

			gpio32_63 = RALINK_REG(RALINK_SYSCTL_BASE+0x624);
			//if (gpio_list_1[i] > 32)
			//	gpio32_63 &= ~(1<<(gpio_list_1[i]-32) );
			
			//printf("GPIO %d HIGH 0~31: %x 32~64: %x\n", gpio_list_1[i], RALINK_REG(RALINK_SYSCTL_BASE+0x620), RALINK_REG(RALINK_SYSCTL_BASE+0x624));
				
			
			gpio_all_high = (unsigned long long)gpio0_31|((unsigned long long)gpio32_63<<32);

			//检查是否有GPIO 跟随情况
			if (gpio_all_low != gpio_all_high) {
				//如果有GPIO跟随改变， 找出改变的GPIO
				val = gpio_all_low ^ gpio_all_high;		//跟随为0 不跟随
				for (k = 0; k < sizeof(gpio_list_1)/sizeof(int); k++) {
					if ( (i != k) && ( (val&((unsigned long long)1<<gpio_list_1[k])) != 0)  && 
						 (HLK_GPIO_pin_list[gpio_list_1[k]] != -1) ) {
						//joind_pin[HLK_GPIO_pin_list[gpio_list_1[i]]] = 1;
						//joind_pin[HLK_GPIO_pin_list[gpio_list_1[k]]] = 1;
						joind_pin[gpio_list_1[i]] = 1;
						joind_pin[gpio_list_1[k]] = 1;
						
						if (NULL == joind_pin_buf) {
							joind_pin_buf = g_joind_pin_buf;
							sprintf(joind_pin_buf, "Joind Pin:");
						}
					}
				}
			}
			
			if (joind_pin_buf != NULL) {
				for (k = 0; k < 64; k++) {
					if (joind_pin[k] > 0) {
						if (0 == m) {
							sprintf(joind_pin_buf+strlen(joind_pin_buf), " %d", k); m =1;
						} else {
							sprintf(joind_pin_buf+strlen(joind_pin_buf), "/%d", k);
						}
					}
				}
				m = 0;
				memset(joind_pin, 0, sizeof(joind_pin));
			}
			set_all_io_as_gpio_in_1(1);
		}
		
		udelay (500000);
		
	} while (0);

	
	if (joind_pin_buf != NULL) {
		printf("%s\n", joind_pin_buf);
		joind_pin_buf = NULL;
		return;
	}

	printf("Pin Short Check Ok\n");
	return;
}

//检查几个循环？
int check_io(int output_gpio)
{
	int i, j;
	int test;
	unsigned int gpio0_31, gpio32_63;
	int m = 0;
	int bad_pin[64] = {0};
	int bad_pin_count = 0;
	
	//输出高

	memset(bad_pin, 0, sizeof(bad_pin));

	for (j = 0; j < 10; j++) {
		if (j % 2 ) {
			set_gpio_high(output_gpio);
			//sleep 50ms
			udelay (50000);
			//检查输入是否为高
			//0~31 32~63
			
			//printf("GPIO ctrl 0 : %x\n", RALINK_REG(RALINK_SYSCTL_BASE+0x600));
			//printf("GPIO0~31 : %x\n", RALINK_REG(RALINK_SYSCTL_BASE+0x620));
			gpio0_31 = RALINK_REG(RALINK_SYSCTL_BASE+0x620);
			gpio32_63 = RALINK_REG(RALINK_SYSCTL_BASE+0x624);
			printf("high: ");
			for (m = 2; m < sizeof(gpio_list)/sizeof(int); m++) {
				if (gpio_list[m] < 32) {
					printf("%d:%d ", gpio_list[m], (gpio0_31>>gpio_list[m])&1);
				} else {
					printf("%d:%d ", gpio_list[m], (gpio32_63>>(gpio_list[m]-32))&1);
				}
			}
			
			printf("\n");

			for (i = 2; i < sizeof(gpio_list)/sizeof(int); i++) {
				if (output_gpio == gpio_list[i]) 
					continue;
				if (gpio_list[i] == 1 || gpio_list[i] == 6)// || gpio_list[i] == 36) 	//做测试		GPIO1 是启动起脚 被去掉了
					continue;
				if ( 0 == gpio_input_is_high(gpio_list[i]) ) {
					bad_pin[HLK_GPIO_pin_list_0[gpio_list[i]]] = 1;
					bad_pin_count++;
				}
			}
		} else {
			set_gpio_low(output_gpio);
			//sleep 50ms
			udelay (50000);
			//检查输入是否为低
			
			//printf("GPIO ctrl 0 : %x\n", RALINK_REG(RALINK_SYSCTL_BASE+0x600)&1);
			//printf("GPIO0~31 : %x\n", RALINK_REG(RALINK_SYSCTL_BASE+0x620));
			gpio0_31 = RALINK_REG(RALINK_SYSCTL_BASE+0x620);			
			gpio32_63 = RALINK_REG(RALINK_SYSCTL_BASE+0x624);
			printf("low:  ");
			for (m = 2; m < sizeof(gpio_list)/sizeof(int); m++) {
				if (gpio_list[m] < 32) {
					printf("%d:%d ", gpio_list[m], (gpio0_31>>gpio_list[m])&1);
				} else {
					printf("%d:%d ", gpio_list[m], (gpio32_63>>(gpio_list[m]-32))&1);
				}
			}
			
			printf("\n");
			for (i = 2; i < sizeof(gpio_list)/sizeof(int); i++) {
				if (output_gpio == gpio_list[i]) 
					continue;
				
				if (gpio_list[i] == 1 || gpio_list[i] == 6)// || gpio_list[i] == 36) 	//做测试		GPIO1 被去掉了
					continue;
				
				if (0 == gpio_input_is_low(gpio_list[i])) {
					bad_pin[HLK_GPIO_pin_list_0[gpio_list[i]]] = 1;
				}
			}
		}
	}

	if (bad_pin_count > 0) {
		printf("BAD Pin : ");
		for (i = 0; i < 64; i++) {
			if (bad_pin[i] > 0)
				printf("%d ", i);
		}
		printf("\n");

		return -1;
	} 

	return 0;
}


//pin脚虚焊测试
void do_pin_rosin_joint_test(void)
{
	unsigned int i = 0;
	int confirm;
	int ret = 0;

	/*	
		GPIO0 ~ GPIO6 GPIO11 GPIO14~ GPIO29 GPIO36~GPIO46 共35个GPIO口 
		对7688的IO口做自检：
		方法：
		使用34个GPIO口做输入 1个GPIO口做输出，进行自检，遍历多有的口
	*/
	
	//设置所有的IO口作为GPIO IN
	set_all_io_as_gpio_in(0);

	set_gpio_out(0);	//把GPIO 0 设置为输出模式 OUTPUT

	//检测GPIO0的输出是否正确
	ret = check_io(0);
	if (ret != 0) {
		printf("RosinJoint Check Res: FAIL\n");
		return;
	}

	printf("RosinJoint Check Res: PASS\n");

	return;
}

