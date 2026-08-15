

基于 **OpenWrt 14.07 (Barrier Breaker)** 的 **MT7621** 平台固件构建工程。
- 官方资料（HLK-7621-ALL-KIT-V2.4 开发板）：<https://www.hlktech.com/Goods-51.html#datum>
- 百度网盘分享（HLK）：<https://pan.baidu.com/s/1jLOFNGjvsZZwDDnIy7wbnA?pwd=83pg> 提取码：`83pg`
- 构建系统：OpenWrt 14.07 官方 buildsystem（ramips 平台 / MT7621）
- 源码目录：`openwrt14.07-SDK-MT7621/`

## 仓库结构

```
mtkopenwrt/                        # Git 仓库根目录
└── openwrt14.07-SDK-MT7621/       # OpenWrt 14.07 SDK 源码
    ├── Makefile                   # 顶层构建入口
    ├── .config                    # 当前构建配置（已纳入版本控制）
    ├── .config.old                # 上次配置自动备份
    ├── config.7621                # MT7621 种子配置
    ├── feeds.conf.default         # 软件源定义
    ├── package/                   # 软件包
    ├── target/                    # 目标平台
    ├── toolchain/                 # 工具链
    └── tools/                     # 构建工具
```

> 构建产物（`bin/` `build_dir/` `dl/` `staging_dir/` `tmp/` `feeds/`）与签名密钥（`key-build*`）已通过 `.gitignore` 排除，不入库。

## 环境依赖

构建前需安装：`gcc`、`binutils`、`bzip2`、`flex`、`python`、`perl`、`make`、`find`、`grep`、`diff`、`unzip`、`gawk`、`getopt`、`libz-dev`、`libc-dev`。

Ubuntu 可执行：

```bash
sudo apt-get install build-essential flex bison python perl unzip gawk gettext libz-dev libncurses5-dev
```

## 构建步骤

```bash
cd openwrt14.07-SDK-MT7621

# 1. 更新并安装软件源
./scripts/feeds update -a
./scripts/feeds install -a

# 2. 配置（可基于 config.7621 起步）
cp config.7621 .config    # 或执行 make menuconfig 手动配置
make defconfig

# 3. 编译（V=s 显示完整编译日志）
make -j$(nproc) V=s
```

固件输出位于 `bin/ramips/` 目录下。

## 配置说明

- `.config`：当前生效的构建配置（已入库，便于精确复现）
- `.config.old`：上次配置的自动备份（已入库）
- `config.7621`：MT7621 平台的种子配置

## 构建产物目录说明

| 目录 | 说明 |
|---|---|
| `dl/` | 下载的源码包缓存 |
| `build_dir/` | 解压与编译中间文件 |
| `staging_dir/` | 工具链与目标文件系统暂存 |
| `bin/` | 最终固件输出 |
| `tmp/` | 构建临时文件 |
| `feeds/` | 克隆的软件源包 |

## 注意事项

- 首次构建会下载全部源码并编译交叉工具链，耗时较长，请预留足够磁盘空间
- 源码源自 OpenWrt 14.07 官方构建系统，许可协议见 `openwrt14.07-SDK-MT7621/LICENSE`
