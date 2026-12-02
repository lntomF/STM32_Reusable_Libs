# STM32_Reusable_Libs（嵌入式可复用组件库）

从 `11_OTA`（STM32F411CEU6 Bootloader 项目）中抽离的可复用代码库，按**零依赖通用工具 → STM32 通用驱动 → OTA 升级套件**三层分类存放，新建其他工程时按需直接拷走即可。

---

## 目录索引

### 1. `01_Core_Utils/` — 通用基础轮子（几乎零平台依赖）

| 目录 | 文件 | 用途 | 依赖 |
|---|---|---|---|
| `ringbuf/` | `ringbuf.h`, `ringbuf.c` | 无锁单生产者/单消费者环形缓冲区（带 `__DMB()` 内存屏障） | `cmsis_compiler.h`（用于 `__DMB()`） |
| `crc32/` | `crc32.h`, `crc32.c` | 标准 IEEE 802.3 CRC32（运行时自初始化查表，与 Python `zlib.crc32` 一致） | 标准 C (`<stdint.h>`) |
| `soft_timer/` | `soft_timer.h` | 裸机非阻塞软定时器（已处理 `HAL_GetTick()` 49.7 天溢出） | `main.h` (`HAL_GetTick`) |

### 2. `02_STM32_BSP/` — STM32 高频通用驱动

| 目录 | 文件 | 用途 | 新工程移植要点 |
|---|---|---|---|
| `uart_dma_idle/` | `bsp_uart.h`, `bsp_uart.c` | Circular DMA + IDLE 不定长串口接收（含卷绕双段拷贝与 ORE 自恢复） | 依赖 `ringbuf`；CubeMX 需开串口 Circular RX DMA 与串口/DMA 中断；换串口号需改 `huart1`/`USART1` |
| `flash_if/` | `flash_if.h`, `flash_if.c` | STM32F4 内部 Flash 扇区擦除、4 字节对齐写入与回读校验 | 更换芯片系列（如 F1/G4/H7）时需改 `FlashIf_GetSector()` 与擦写 HAL 调用；依赖 `board_config.h` 里的 `MCU_FLASH_BASE`/`MCU_FLASH_SIZE` |
| `pingpong_storage/` | `boot_meta.h`, `boot_meta.c` | 双扇区乒乓掉电安全参数存储（擦旧写新 + `seq` + `CRC32` + 末字写 `magic`） | 依赖 `flash_if`、`crc32`、`flash_map.h`；可把 `boot_meta_t` 换成任意业务配置结构体，要求占用两个独立物理 Flash 扇区 |

### 3. `03_OTA_Bootloader_Kit/` — A/B 双槽串口 OTA 完整套件

| 目录 | 文件 | 用途 |
|---|---|---|
| `config/` | `board_config.h`, `flash_map.h` | 芯片 Flash/SRAM 边界、软复位共享邮箱 (`BOOT_REQ_RAM_ADDR`)、8 扇区 A/B 双槽分区宏 |
| `bootloader/` | `fw_image.h`, `slot_if.h/c`, `ota_proto.h/c`, `boot_jump.c` | 512B 包头校验、串口二进制协议状态机（`AA 55` + 幂等重传 + 超时复位 + 错槽拦截）、6 步清场跳转 |
| `linker/` | `boot.sct`, `app_a.sct`, `app_b.sct` | Keil ARMCC 散列加载脚本（预留 SRAM 顶部 16B 邮箱 + A/B 槽位映射） |
| `pc_tools/` | `fw_proto.py`, `fw_pack.py`, `fw_flash.py`, `fw_fault.py` | PC 端打包、A/B 自动选槽串口升级与故障注入脚本（依赖 `pyserial`） |

---

## 新项目快速接入清单

1. **只复用基础驱动（不带 OTA）**：拷走 `01_Core_Utils/` + `02_STM32_BSP/uart_dma_idle/`，在 CubeMX 开启 USART Circular RX DMA，初始化时调 `BSP_UART_Init()` 即可。
2. **整套复用 A/B 双槽 OTA（同一芯片 STM32F411CEU6）**：
   - 保持 `11_01_Boot` 不变；
   - 新 App 工程只需引入 `board_config.h`、`flash_map.h`、`soft_timer.h` 和 `uart_dma_idle/`；
   - Keil 改用 `app_a.sct` / `app_b.sct` 并配置 `fromelf --bin --output=@L.bin !L`；
   - App 的 `main()` 在 `HAL_Init()` 前加 `SCB->VTOR = APP_VECTOR_ADDR; __DSB(); __ISB(); __enable_irq();`。
3. **跨芯片移植 OTA**：先按新芯片修改 `config/board_config.h`、`config/flash_map.h`、`linker/*.sct` 与 `flash_if.c`，再按常规流程编译即可。
