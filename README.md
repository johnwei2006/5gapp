# 5gapp · LoRa / MQTT 网关

Linux ARM 网关应用。SX1302 转发器负责射频收发，主循环处理上报、确认、重试和节点升级，MQTT 客户端负责平台通信。5G 模组提供网络连接。

## 从源码验证

在仓库根目录执行。主机测试依赖 GNU Make、C 编译器和 pthread，不需要网关或 MQTT 服务：

```sh
make test
make sanitize
```

完整验证需 Docker，可直接在 macOS 或 Linux 上执行：

```sh
sh tests/check.sh
```

脚本构建 Debian 交叉工具链镜像，运行 ASan/UBSan 测试、两种 ARM 构建、QEMU 配置检查、SQLite 和 OTA 状态测试，最后用独立的 Mosquitto 容器验证 MQTT。测试期间代理和客户端只共享回环网络，不发布端口。首次拉取镜像和安装编译工具需要联网。

- `tests/bridge.c` 使用生产核心、MQTT 实现和收发队列，替代射频入口、看门狗、系统命令及 NTP。上行确认必须在首次重发前清队，下行检查 PULL_RESP 内容，不代表无线发射成功。
- `tests/state.c` 用真实 SQLite 和临时文件，替代时钟、HTTP、MQTT 发送、升级脚本和固件路径。测试进程只在空目录运行。
- `tests/gateway.json` 是应用配置测试样本，**不是可烧录的板级配置**。没有 GPIO、SPI 或设备脚本的开发机不要无参数启动服务。

## 交叉编译

```sh
make -j4 CROSS_COMPILE=arm-linux-gnueabi-
make -j4 CROSS_COMPILE=arm-linux-gnueabi- HISTORY=1
make clean
```

默认工具链前缀为 `arm-linux-`，也可直接传 `CC`。产物是 `output/lora-gateway`。默认不编译 SQLite；需要离线历史时加 `HISTORY=1`。切换选项会重编，项目子目录无需单独执行 make。

HAL 按原 SPI 版本从源码构建。仓库里的 HAL 目标文件和旧 Windows 编译数据库不参与构建。HTTP 库默认链接 `libhttp/libghttp.a`，这是随项目提供的 ARM 预编译库，可用 `GHTTP=/path/to/libghttp.a` 替换。**部署时必须匹配目标板的 CPU、浮点 ABI、动态加载器和 libc**；Debian/QEMU 测试产物不等于设备固件。

## 配置与启动

在目标架构上，先检查应用配置；可传文件路径，默认读当前目录的 `global_conf.json`：

```sh
./output/lora-gateway --check-config tests/gateway.json
./output/lora-gateway --check-config
```

通过后，无参数运行 `./output/lora-gateway` 才会启动硬件与网络。检查模式不启动这些服务，也不改写配置。它检查下列应用字段，不检查转发器的全部板级参数：

- `gwConf.projectid`、`gatewayid`、`serverAddress` 必填。网关 ID 为至多 16 位十六进制，可带 `0x`。MQTT 保留原文，射频协议使用低 32 位。客户端 ID 在内存生成，不再回写 JSON。
- `keepaliveInterval`、`heartbeatInterval` 为 0–65535 的整数秒，运行时最低 60 秒。`enableGPS` 接受布尔值或 0/1，`fakeGPS` 为纬度、经度、海拔。
- `SX130x_conf.radio_0.freq` 和 `radio_1.freq` 单位为 Hz，必须成对命中 [Config.c](Config.c) 的频组表；未知组合不再回退到第 0 组。
- 可选的 `VERSION` 始终从工作目录读取。正常启动另需完整的 `gateway_conf`、射频配置、目标板设备节点及复位脚本。

## 运行约定

- [CoreService.c](CoreService.c) 只协调任务和事件。上行队列由主循环独占，MQTT 回调通过调度器交付确认。[Uplink.h](Uplink.h) 定义容量、重试间隔和次数。延迟到达的任一次有效确认都能结束该包，未发送的包不会误匹配 MID 0。
- [CSLora.c](CSLora.c) 在同一把锁内完成下行选择与摘取。控制包优先，普通包先进先出。目的缓冲区不足时保留原包。平台的下行回执只表示已入队。
- 开启历史后，符合原协议条件的离线包写入 `lora.db`。历史消息由 MQTT 客户端接受后才在事务中转入已上报表；这不是平台业务确认。进程中断时可能重复上报。
- OTA 下载写入同目录临时文件，沿用原协议的 MD5 校验，通过后才替换指定固件。校验失败保留旧文件；不清空共享临时目录。节点升级依赖设备回执；网关升级脚本退出码不证明重启后版本已生效。
