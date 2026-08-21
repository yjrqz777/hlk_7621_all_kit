# HLK-7621 编译 OpenWrt 24.10.8 —— 工程状态与操作手册

> 本文档汇总 HLK-7621-ALL-KIT 开发板从 OpenWrt 14.07 demo 迁移到 OpenWrt 24.10.8 的所有已确认事实、决策和操作步骤。
> 所有硬件信息均来自板子实测（u-boot printenv、sf probe、demo 固件 /proc/mtd、/proc/cmdline、mtd 内容 hexdump），不是推测。

## 一、工作区结构

| 路径 | 说明 |
|---|---|
| `openwrt-24.10.8/` | 主线 OpenWrt 24.10.8 完整源码（内核 6.6，musl），**尚未开始编译** |
| `openwrt-24.10.8.tar.gz` | 上述源码的压缩包（解压后 84MB） |
| `openwrt14.07-SDK-MT7621/` | 官方 demo SDK（OpenWrt 14.07，内核 3.10 + uclibc），仅作硬件参考；其中厂商闭源组件（nvram/rdm/mt76x2e 等）在主线中不存在也不需要 |
| `doc/` | 空目录 |

## 二、板子硬件事实（已实测确认）

| 项目 | 值 | 证据 |
|---|---|---|
| SoC | MT7621AT，双核 880MHz（ramips/mt7621） | 设备识别 |
| Flash | **W25Q256，32MB**（u-boot 只能访问低 16MB，Linux 可访问全部） | u-boot `sf probe` |
| 内存 | 256MB DDR3（0x2000000） | 旧 SDK MT7621.dts |
| 串口 | u-boot 控制台 = UART0（uartlite0 @ 0x1e000c00）@ **115200** | u-boot env（stdin/stdout/stderr=uartlite0） |
| 内核 console 决策 | **ttyS0 @ 115200**（与 u-boot 同口同速，用户已选定） | 主线中 UART0 即 ttyS0（alias serial0） |
| demo 内核曾用 | ttyS1 @ 57600（老内核编号习惯，不照搬） | demo 的 /proc/cmdline |
| 内核加载偏移 | **0x50000** | demo /proc/mtd mtd4 offset |
| 内核格式 | **uImage**（魔数 27 05 19 56），主线默认 `uImage lzma` 直接可用，**不需要 FIT** | hexdump /dev/mtd4 |
| 加载地址 | 0x80001000（MT7621 标准值） | 旧 SDK kernel_entry |
| u-boot 网络 | ipaddr=192.168.1.1，serverip=192.168.1.2 | u-boot env |
| u-boot 类型 | MTK 定制 u-boot（bootcmd=mtkautoboot，fdtcontroladdr=8ffe8370） | u-boot env |
| 引导链 | u-boot 读 flash 0x50000 的 uImage 并 bootm，无需 u-boot 侧 DTB（内核用 append-dtb 自带 DTB） | 实测链路 |

## 三、分区表（厂商 demo 固件原生布局，作为新固件的对齐基准）

来自 demo 固件 `/proc/mtd`（该表是出厂验证过的"标准答案"，u-boot 引导链路以此为准）：

| mtd | 名称 | 范围 | 大小 |
|---|---|---|---|
| mtd0 | ALL | 0x0 到 0x2000000 | 32MB 整片 |
| mtd1 | Bootloader | 0x0 到 0x30000 | 192KB |
| mtd2 | Config | 0x30000 到 0x40000 | 64KB |
| mtd3 | Factory | 0x40000 到 0x50000 | 64KB（校准/MAC 数据区） |
| mtd4 | firmware | **0x50000 到 0x2000000** | 0x1fb0000（32448KiB） |
| mtd5 | rootfs | firmware 内部 | squashfs |
| mtd6 | rootfs_data | firmware 内部 | overlay 可写区 |

demo 的 cmdline 原文：`console=ttyS1,57600n8 root=/dev/mtdblock5 rootfstype=squashfs,jffs2`

## 四、板级支持文件（尚未写入源码树，编译前必须添加）

### 文件 1：`target/linux/ramips/dts/mt7621_hilink_hlk-7621.dts`（新建）

```dts
#include "mt7621.dtsi"

/ {
	compatible = "hilink,hlk-7621", "mediatek,mt7621-soc";
	model = "Hi-Link HLK-7621";

	chosen {
		bootargs = "console=ttyS0,115200";	/* 与 u-boot 同一串口、同速率 */
	};
};

&spi0 {
	status = "okay";

	flash@0 {
		compatible = "w25q256", "jedec,spi-nor";
		reg = <0>;
		spi-max-frequency = <50000000>;

		partitions {
			compatible = "fixed-partitions";
			#address-cells = <1>;
			#size-cells = <1>;

			partition@0 { label = "Bootloader"; reg = <0x0 0x30000>; read-only; };
			partition@30000 { label = "Config"; reg = <0x30000 0x10000>; read-only; };
			partition@40000 { label = "Factory"; reg = <0x40000 0x10000>; read-only; };
			partition@50000 {
				compatible = "denx,uimage";	/* 分区开头是 uImage，u-boot 直接 bootm */
				label = "firmware";
				reg = <0x50000 0x1fb0000>;	/* 0x50000 到 32MB 末尾 */
			};
		};
	};
};

&gmac1 { status = "okay"; label = "wan"; phy-handle = <&ethphy4>; };
&ethphy4 { /delete-property/ interrupts; };

&switch0 {
	ports {
		port@0 { status = "okay"; label = "lan1"; };
		port@1 { status = "okay"; label = "lan2"; };
		port@2 { status = "okay"; label = "lan3"; };
		port@3 { status = "okay"; label = "lan4"; };
	};
};

&pcie { status = "okay"; };

&state_default {
	gpio { groups = "jtag", "wdt"; function = "gpio"; };
};
```

### 文件 2：`target/linux/ramips/image/mt7621.mk` 末尾追加

```makefile
define Device/hilink_hlk-7621
  DEVICE_VENDOR := Hi-Link
  DEVICE_MODEL := HLK-7621
  DEVICE_PACKAGES := kmod-usb3 kmod-mt76x2
  IMAGE_SIZE := 32448k
endef
TARGET_DEVICES += hilink_hlk-7621
```

注意：DTS 刻意未写 LED/按键（GPIO 定义未知，写错会导致起不来），系统跑通后再对照原理图补充。MAC 也未接 nvmem（Factory 分区内可能存有 MAC，后续可加）。

## 五、构建环境事实（已探明，影响执行方式）

- **根文件系统只读，sudo/apt 均不可用 → 无法安装任何系统包，不要尝试 apt**。
- 编译所需工具已全部存在：gcc/g++ 11.4、make 4.3、bison、flex、gawk、perl、python3.10、git、zlib.h、ncurses.h、msgfmt、m4、bzip2、unzip、rsync、file、wget、curl。
- 缺失但**不影响本构建**：gcc-multilib（24.10 宿主工具为 64 位）、python3-pyelftools（仅 FIT 需要，我们用 uImage）、swig。
- 网络：`git.openwrt.org`（git 协议）通，`downloads.openwrt.org` 通；**GitHub 不通（403），禁用 GitHub 镜像方案**。
- feeds.conf.default 的 feeds 全部指向 git.openwrt.org 的固定 commit，可达。

## 六、编译步骤

```bash
cd /home/yjrqz/hlk_7621_all_kit/openwrt-24.10.8

# 1. 添加第四节的两个板级文件

# 2. 更新 feeds（约 5 到 15 分钟）
./scripts/feeds update -a
./scripts/feeds install -a

# 3. 配置（方式 B：直接写 .config，然后 defconfig）
#    新建 .config 写入：
#    CONFIG_TARGET_ramips=y
#    CONFIG_TARGET_ramips_mt7621=y
#    CONFIG_TARGET_ramips_mt7621_DEVICE_hilink_hlk-7621=y
#    CONFIG_PACKAGE_luci=y
#    CONFIG_PACKAGE_luci-i18n-base-zh-cn=y
make defconfig
#    验证：grep CONFIG_TARGET_ramips_mt7621_DEVICE_hilink_hlk-7621 .config 应为 =y
#    （方式 A：make menuconfig → MediaTek Ralink MIPS → MT7621 based boards → Hi-Link HLK-7621
#      再加 LuCI → luci 和 luci-i18n-base-zh-cn）

# 4. 预下载（约 2 到 3GB，20 到 40 分钟）
make -j16 download

# 5. 编译（首次约 1.5 到 2.5 小时）
make -j16 V=s
```

产物位于 `bin/targets/ramips/mt7621/`：
- `openwrt-24.10.8-ramips-mt7621-hilink_hlk-7621-initramfs-kernel.bin`（uImage，整包从 RAM 启动，验证用）
- `openwrt-24.10.8-ramips-mt7621-hilink_hlk-7621-squashfs-sysupgrade.bin`（落盘用）

大小预估：sysupgrade 约 10 MB 到 13 MB，initramfs 约 8 MB 到 11 MB；firmware 分区上限 32448 KiB，剩余 20 MB 以上为 rootfs_data。

## 七、启动验证与落盘（安全规则）

1. **验证用 initramfs，从 RAM 启动，完全不碰 flash**。PC 配静态 IP 192.168.1.2（u-boot 的 serverip），开 tftp 服务指向固件目录，板子进 u-boot：
   ```
   tftpboot 0x80001000 openwrt-24.10.8-ramips-mt7621-hilink_hlk-7621-initramfs-kernel.bin
   bootm 0x80001000
   ```
   串口 115200 可见内核日志，系统起来后 ip addr 应有 192.168.1.1。
2. **落盘只用 sysupgrade**（只写 firmware 分区 0x50000 之后，Bootloader/Config/Factory 不碰）：
   ```bash
   sysupgrade -n /tmp/openwrt-24.10.8-ramips-mt7621-hilink_hlk-7621-squashfs-sysupgrade.bin
   ```
3. **红线**：不要 `mtd write` 整片（mtd0 ALL）或写 mtd1 Bootloader，否则会损坏引导器。
4. 当前板子状态：用户曾出现"固件没了回到 u-boot"（即 0x50000 处无有效 uImage），后已刷回 demo 固件正常。firmware 区域内容不影响新固件刷写。

## 八、排错速查

| 现象 | 处理 |
|---|---|
| 编译报缺工具/头文件 | grep 日志定位是哪个包；uImage 路径理论上不会触发缺 multilib/pyelftools/swig |
| 串口无输出 | 速率设 115200；确认线在 UART0 口（能看到 u-boot 的那个口） |
| 卡在 Starting kernel | 确认 flash 0x50000 处是 uImage（u-boot 里 `sf read 0x80001000 0x50000 0x40; md.b 0x80001000 0x20` 应见 27 05 19 56）；确认烧的是 initramfs-kernel.bin |
| 网口不亮/无网 | 检查 switch0/gmac1 段；WAN/LAN 口序按板子丝印微调 |
| make download 慢/失败 | GitHub 源不可用；git.openwrt.org 协议是通的，重试即可 |
| 启动后 ping 不通 | ip link 看 eth 状态；核对 /etc/config/network 的 lan 口 |

## 九、遗留事项

- [ ] 两个板级文件写入源码树（用户当前选择自己执行，未写入）
- [ ] feeds 更新、配置、编译（未开始）
- [ ] LED/按键 GPIO 定义（需板子原理图）
- [ ] Factory 分区内容核对（校准数据/MAC），可接 nvmem
- [ ] WAN/LAN 口序实测验证
- [ ] 若需 ttyS1 输出：DTS 需补 uartlite1 节点（寄存器 0x1e001000，中断号待核实，主线 dtsi 无此节点）
