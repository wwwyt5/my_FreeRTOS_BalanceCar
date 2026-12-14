# 双轮自平衡车 · STM32F103 + FreeRTOS

STM32F103C8T6 双轮自平衡车完整固件：MPU6050 姿态解算 + 编码器测速 + TB6612 双电机驱动 +
直立/速度/转向三环串级 PID，配套 nRF24L01 无线手柄（含 PID 在线调参）、蓝牙 + VOFA+ 实时波形。

| 主控 MCU | 实时系统 | 控制频率 | 无线链路 | 构建 |
| --- | --- | --- | --- | --- |
| STM32F103C8T6（Cortex-M3, 72 MHz, 64 KB Flash / 20 KB RAM） | FreeRTOS + CMSIS-RTOS2 | 直立环 100 Hz，速度环 20 Hz | nRF24L01 2.4 GHz | CMake + arm-none-eabi-gcc + Ninja |

---

## 1. 项目结构

本仓库包含两个可以独立编译、独立烧录的工程，成对使用：

```
.
├── phc/                        # ① 车体主控（平衡车本体）
│   ├── app/                    #   业务任务层：每个任务一个 .c
│   │   ├── task_Control.c      #     100Hz 直立环 + 转向环
│   │   ├── task_speed.c        #     20Hz 速度环
│   │   ├── task_comm.c         #     VOFA+ 上行波形
│   │   ├── task_remote.c       #     nRF 手柄收包 / 回传 PID
│   │   ├── task_display.c      #     OLED 状态刷新
│   │   └── task_key.c          #     按键 + LED 心跳
│   ├── hardware/               #   外设驱动：MPU6050 / OLED / TB6612 / 编码器 / NRF24L01 / 串口 / 蓝牙
│   ├── system/                 #   算法与基础组件：PID、姿态、定点格式化、定时器
│   ├── Core/                   #   CubeMX 生成的 HAL 初始化、FreeRTOS 配置、中断
│   ├── Middlewares/            #   FreeRTOS 内核
│   ├── Drivers/                #   CMSIS + STM32F1 HAL
│   ├── phc.ioc                 #   CubeMX 工程文件（引脚/时钟配置的唯一真源）
│   ├── 日志.md                  #   开发踩坑日志
│   └── VOFA蓝牙调试指南.md       #   上位机联调说明
│
└── remote/                     # ② 无线手柄（遥控器）
    ├── App/                    #   任务层：收包 / 按键 / 摇杆采样 / 控制 / 显示
    ├── hardware/               #   NRF24L01 / OLED / 按键 / ADC
    ├── system/                 #   ADC 采样封装、定时器
    └── remote.ioc              #   CubeMX 工程文件
```

硬件接线、时钟、定时器、FreeRTOS 任务属性都写在 `.ioc` 里，重新生成代码不会丢配置。

---

## 2. 系统组成

```mermaid
flowchart LR
    subgraph "手柄 remote"
        JOY["双摇杆 ADC"] --> CTL1["打包 32 字节数据包"]
        KEY1["12 键矩阵"] --> CTL1
        CTL1 --> NRF1["nRF24L01"]
        NRF1 --> OLED1["OLED 状态 / PID 显示"]
    end

    NRF1 <-->|2.4GHz 10ms| NRF2

    subgraph "车体 phc"
        NRF2["nRF24L01"] --> REMOTE["RemoteTask 解析"]
        MPU["MPU6050"] --> ATT["互补滤波"]
        ENC["编码器 ×2"] --> SPD["速度环 20Hz"]
        ATT --> ANG["直立环 100Hz"]
        SPD --> ANG
        ATT --> TURN["转向环 100Hz"]
        ANG --> MIX["左右轮差速合成"]
        TURN --> MIX
        MIX --> TB["TB6612"]
        TB --> MOTOR["双直流减速电机"]
        UART["USART2 蓝牙"] --> VOFA["VOFA+ 上位机"]
    end
```

---

## 3. 硬件与接线

### 3.1 车体主控（`phc/`）

| 功能 | 器件 / 外设 | 引脚 | 说明 |
| --- | --- | --- | --- |
| 姿态 | MPU6050 | PB10 = SCL，PB11 = SDA | **软件 I2C**（硬件 I2C1 已重映射给 OLED），量程 ±16 g / ±2000 °/s |
| 显示 | OLED SSD1306 | PB8 = SCL，PB9 = SDA | 硬件 I2C1 重映射，6 行状态 |
| 电机驱动 | TB6612FNG ×1 | TIM2_CH1 = PA0，TIM2_CH2 = PA1 | PWM 10 kHz（72 MHz / 72 / 100） |
| 电机方向 | 左轮 M_L1/M_L2，右轮 M_R1/M_R2 | PB12 / PB13，PB14 / PB15 | IN1=IN2=1 刹车，=0 滑行 |
| 左轮编码器 | TIM3 编码器模式 | PA6 / PA7 | 4 倍频，实测 409 计数/圈 |
| 右轮编码器 | TIM4 编码器模式 | PB6 / PB7 | 同上 |
| 蓝牙 | JDY-31（SPP） | USART2：PA2 = TX，PA3 = RX | 9600 8N1，接 VOFA+ |
| 调试串口 | USB-TTL | USART1：PA9 = TX，PA10 = RX | 115200，镜像同一份数据，用于隔离"蓝牙不通" |
| 无线 | nRF24L01 | CE = PA8，CSN = PA15，SCK = PB3，MISO = PB4，MOSI = PB5 | **软件 SPI**；PB3/PB4/PA15 是 JTAG 脚，初始化里关掉 JTAG |
| 按键 | K1~K4 | PB1 / PB0 / PA5 / PA4 | K1 = 启动/停止 |
| 心跳灯 | LED | PC13 | 1 Hz 正常运行，5 Hz 表示栈溢出钩子触发 |

### 3.2 无线手柄（`remote/`）

| 功能 | 器件 / 外设 | 引脚 |
| --- | --- | --- |
| 摇杆 | 双摇杆电位器 | ADC1 通道 0~3（PA0~PA3）→ LH / LV / RH / RV |
| 按键 | 12 键 | PA4~PA7、PB0~PB2、PB5、PB6、PB10、PA11、PA12 |
| 显示 | OLED SSD1306 | I2C |
| 无线 | nRF24L01 | 软件 SPI：CE = PB11，CSN = PB12，SCK = PB13，MISO = PB14，MOSI = PB15，IRQ = PA8（EXTI） |

---

## 4. 软件架构

三层分工，尽量让"算法"和"外设"互不耦合：

- `app/`：任务组织与业务逻辑（谁在什么周期做什么）
- `system/`：PID、姿态解算、定点格式化等纯算法/工具，不碰寄存器
- `hardware/`：只做寄存器/时序，不写业务判断

### 4.1 车体任务划分

优先级原则：**周期越短、越影响安全 → 优先级越高**；所有任务用 `osDelayUntil` 固定节拍，不用 `osDelay` 累计漂移。

| 任务 | 周期 | 优先级 | 栈 | 职责 |
| --- | --- | --- | --- | --- |
| ControlTask | 10 ms | High | 768 B | 读 MPU6050、互补滤波、直立环 + 转向环、输出 PWM |
| SpeedTask | 50 ms | AboveNormal | 512 B | 编码器采样、速度环 → 目标倾角 |
| RemoteTask | 10 ms | Normal | 512 B | nRF 收包、链路超时判定、回传 PID |
| CommTask | 20 / 50 ms | Normal | 1 KB | VOFA+ 上行帧（按波特率自动选周期） |
| DisplayTask | ~100 ms | Low | 1.5 KB | OLED 刷新 |
| KeyTask | 10 ms | Low1 | 512 B | K1 启停 + LED 心跳 |

FreeRTOS 关键配置：`heap_4`，`configTOTAL_HEAP_SIZE = 10240`，`configCHECK_FOR_STACK_OVERFLOW = 1`，
`configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY = 5`（USART2 中断 = 5，TIM1 时基 = 15）。

### 4.2 手柄任务划分

| 任务 | 优先级 | 职责 |
| --- | --- | --- |
| RecvTask | Realtime | nRF 中断信号量触发，收车体回传包 |
| CtrlTask | High | 按键事件 → 模式/参数状态机，10 ms 打包发送 |
| KeyTask | AboveNormal | 12 键扫描去抖，投递消息队列 |
| ADCTask | Normal | 四通道摇杆采样 + 死区处理 |
| DisplayTask | Low | OLED 显示当前环/参数/步长 |

### 4.3 控制数据流

```mermaid
flowchart TD
    A["MPU6050 原始 ax / ay / az / gy"] --> B["AngleAcc = -atan2f(ax, az)"]
    B --> C["互补滤波 α = 0.01<br/>Angle = α·Acc + (1-α)·(Angle + GY·dt)"]
    C --> D["直立环 PID 100Hz"]
    E["编码器 Δ计数 50ms"] --> F["AveSpeed（RPS）"]
    F --> G["速度环 PID 20Hz，输出 = 目标倾角（±6°）"]
    G -->|改写 Target| D
    H["陀螺 GZ → YawRate"] --> I["转向环 PID 100Hz，输出 = 差速（±30）"]
    D --> J["LeftPWM = 直立 + 差速/2"]
    I --> J
    J --> K["RightPWM = 直立 - 差速/2"]
```

---

## 5. 控制算法

### 5.1 姿态解算

- 加速度计角度：`AngleAcc = -atan2f(AX, AZ)`。相对 `asin` 而言，`atan2` 在 `AZ → 0`（接近 90°）时不放大误差，也能给出全范围角度、避开 C 语言强转截断（改用前实测一直卡在 177°）。
- 陀螺积分 + 加速度计修正：一阶互补滤波，`α = 0.01`（100 Hz 下等效时间常数约 1 s）。低频信加速度计、高频信陀螺。
- 陀螺零偏：上电静止采 200 次 GZ 求均值（约 400 ms，**标定时车必须静止**）。

### 5.2 三环串级 PID

| 环 | 周期 | 输入 → 输出 | 输出限幅 |
| --- | --- | --- | --- |
| 直立环（内环） | 100 Hz | （目标倾角 − 实测倾角）→ PWM | ±100 |
| 速度环（外环） | 20 Hz | （目标速度 − 实测速度）→ **目标倾角** | ±6° |
| 转向环 | 100 Hz | （目标偏航角速度 − 实测 GZ）→ 左右轮差速 | ±30 |

要点：**速度环的执行量是"给直立环的目标角度"** —— 车想加速必须先往前倾；内环带宽必须明显高于外环，否则两环互相追打，表现为低频窜动。

```math
u(k) = K_p\,e(k) + K_i \sum_{i=0}^{k} e(i)\,T + K_d\,\frac{e(k)-e(k-1)}{T}
```

工程上做了三处改造：

1. **微分先行**：`DOut = -Kd·(Actual - Actual1)`，只对测量值微分，避免目标角度突变时的微分冲击。
2. **抗积分饱和**：积分项单独限幅到 `[OutMin, OutMax]`，输出再整体限幅；启停时清积分。
3. **死区补偿**：输出落在 `(0.1, DeadZone)` 时直接抬到 `DeadZone`，越过静摩擦与减速箱间隙，避免小角度推不动。

### 5.3 关键参数（`system/timer.c` 中的 `g_ctrl`）

| 参数 | 值 | 说明 |
| --- | --- | --- |
| 直立环 Kp / Ki / Kd | 5.62 / 0.06 / 0.67 | 实测整定 |
| 机械零位 `ZeroOffset` | 2.36° | 实测标定，替代原来写死的 -1.3° |
| 死区补偿 `DeadZone` | 1.5 | 最小启动占空比 |
| 速度环 Kp / Ki / Kd | 3.4 / 0.05 / 0 | 输出限幅 6° |
| 转向环 Kp / Ki / Kd | 0.61 / 0.1 / 0 | `TurnSign = -1`（+1 时为正反馈），默认关闭，手柄上线后自动开启 |
| 编码器常数 | 409 计数/圈，`RPM = Δ×1200/409` | 1200 = 60 / 0.05 s |

参数全部可在运行中通过手柄或蓝牙命令覆盖；掉电不保存（改默认值需改 `timer.c`）。

### 5.4 安全策略

| 场景 | 动作 |
| --- | --- |
| 启动时 \|倾角\| > 30° | 拒绝启动，OLED 提示 |
| 运行中 \|倾角\| > 45° | 立即停机（判定摔车） |
| PWM 输出 | 限幅 ±100 |
| 手柄失联 | **只清摇杆目标、保持平衡，不直接断电**——平衡中的车瞬间切电会摔 |
| 急停 | 车体 K1 按键 / 手柄按键，两手都有 |
| 栈溢出 | `vApplicationStackOverflowHook` 里 LED 5 Hz 快闪 |

---

## 6. 通信协议

### 6.1 手柄 → 车体（32 字节定长包，10 ms 一包）

| 字节 | 内容 |
| --- | --- |
| 0 | 帧头 `0x00` |
| 1 | 左摇杆 LV（前后，±3 死区） |
| 2 | 右摇杆 RH（转向） |
| 5 | 启停键 |
| 6 | 模式：0 = 驾驶，1 = 调参 |
| 7 | 高位 = 当前环（0 直立 / 1 速度 / 2 转向），低位 = 当前参数（0 Kp / 1 Ki / 2 Kd） |
| 8 | 本帧参数增量（有符号） |
| 9 | 步长选择（0 = 0.01，1 = 0.1） |

双方必须一致：地址 `0x11 22 33 44 55`、5 字节地址宽度、2 Mbps、2.402 GHz、开启自动应答、重传 3 次。

### 6.2 车体 → 手柄

回传当前三环 PID（`0xAA` + Kp/Ki/Kd×100，大端），供手柄屏显，方便边推摇杆边看参数。

### 6.3 车体 → 上位机（VOFA+）

- 默认 **FireWater** 文本协议：`angle,target,speed,yaw,pwm\n`，2 位小数，5 通道；
- 预留 **JustFloat** 开关（`VOFA_USE_JUSTFLOAT`）：`float32` 小端 + 帧尾 `00 00 80 7F`；
- 上行帧用 `HAL_UART_Transmit_IT` 非阻塞发送，**上一帧没发完就整帧丢弃**，保证每帧完整（FireWater 缺换行就永远不解析）；
- 蓝牙只保留上行波形，调参入口统一走手柄（`BT_CMD_ENABLE = 0`，原文本调参代码保留可一键恢复）。

---

## 7. 编译与烧录

### 依赖

| 工具 | 版本 |
| --- | --- |
| arm-none-eabi-gcc | 13.3.1（本仓库验证版本） |
| CMake | ≥ 3.22（工程自带 `CMakePresets.json`） |
| Ninja | 任意较新版本 |
| 烧录 | OpenOCD 或 STM32CubeProgrammer + ST-Link |
| 可选 | STM32CubeMX（改引脚/时钟后重新生成）、CLion（一键编译烧录） |

### 编译

```bash
# 车体主控
cd phc
cmake --preset Debug
cmake --build --preset Debug          # 产物 build/Debug/phc.elf

# 无线手柄
cd remote
cmake --preset Debug
cmake --build --preset Debug          # 产物 build/Debug/remote.elf
```

### 烧录

```bash
# 方式一：STM32CubeProgrammer
STM32_Programmer_CLI -c port=SWD -w build/Debug/phc.elf -v -rst

# 方式二：OpenOCD + ST-Link
openocd -f interface/stlink.cfg -f target/stm32f1x.cfg \
        -c "program build/Debug/phc.elf verify reset exit"
```

改硬件配置请用 CubeMX 打开 `phc/phc.ioc` / `remote/remote.ioc` 重新生成；工程开了 CMake 导出，
`.ioc` 里的任务属性、堆大小也会一起生成，避免手改被覆盖。

---

## 8. 上手步骤

1. **先烧手柄，再烧车体**（车体上电会做陀螺零偏标定，必须静止放在水平面上）。
2. 确认车体 LED 1 Hz 心跳、OLED 显示角度接近 0°；用 VOFA+ 看波形确认姿态正负号正确。
3. **手扶车体向前倾**，轮子应朝倾斜方向加速（把轮子"追"到重心下）——反了说明极性错，改 PWM 符号。
4. 按 K1 启动：先只开直立环，调 Kp 到"刚好有点抖"再退一点，加 Kd 压住，最后补很小的 Ki。
5. 直立稳定后再开速度环（`SpdEnable`），最后让手柄上线自动开转向环；扭一下车身，轮子应反向拧回，若越转越快就是正反馈（翻 `TurnSign`）。
6. 参数在线调整：手柄拨到调参模式（KEY_10），选环（KEY_3/4）、选参数（KEY_1/2）、切步长（KEY_7），锁定后（KEY_8）用 KEY_5/6 增减。

---

## 9. 踩过的坑（详见 [`phc/日志.md`](phc/日志.md)）

| 现象 | 根因 | 处理 |
| --- | --- | --- |
| 蓝牙一收到数据就整机卡死，OLED 停在最后一帧 | CommTask 栈只有 512 B，`snprintf("%.2f")` 调用链 `_svfprintf_r` + `_printf_float` + `_dtoa_r`（内部还会 `malloc`）约 600 B，击穿栈踩坏 FreeRTOS 堆 | 任务内禁用浮点 printf，自写定点格式化 `Fmt_Fixed()` + 手写浮点解析；去掉 `-u _printf_float`；CommTask 栈加到 1 KB；开栈溢出检查 |
| 角度永远卡在 177° | 传感器零偏 + C 语言强转截断 | 改用 `atan2f` 并标定机械零位 |
| 陀螺积分恒为 0 | 局部变量没加 `static`，每次进函数被清零；且 `0.001` 整数除法陷阱 | 改 `static` / 改浮点常数 |
| 实测 `dt` 高达 153 ms | 裸机大循环里 OLED 阻塞刷屏把控制周期拖长 | 迁移到 FreeRTOS，控制与显示分离，`osDelayUntil` 固定节拍，`dt` 稳定 < 10 ms |
| 串口偶尔"永久失聪" | `HAL_UART_Receive_IT` 在中断里返回 `HAL_BUSY`，或 ORE 溢出后 HAL 不自动重挂接收 | 任务级接收看门狗每周期检查 `RxState` 补挂；实现 `HAL_UART_ErrorCallback` 清标志并重挂 |
| 转向环一开就自己越转越快 | 陀螺方向与电机差速方向组合成正反馈 | 实测 `TurnSign = -1` |
| 蓝牙模块冒烟 | 调试时 VCC/GND 接反 | 换模块，改成断电接线 |

---

## 10. 资源占用

| 工程 | Flash | RAM | 说明 |
| --- | --- | --- | --- |
| `phc`（车体） | 46,236 B / 64 KB（70.6%） | 17,928 B / 20 KB（87.5%） | 含 10 KB FreeRTOS 堆 |
| `remote`（手柄） | 61,152 B / 64 KB（93.3%） | 18,264 B / 20 KB（89.2%） | Flash 余量很小，加功能前先瘦身 |

---

## 11. 已知不足与后续计划

- 参数掉电不保存 → 计划存入 Flash 最后一页（本工程未占用）；
- 姿态只有一阶互补 → 可升级二阶互补或卡尔曼（状态 `[angle, gyro_bias]`）；
- 低速测速量化误差大 → 换 M/T 法或输入捕获；
- 无独立看门狗 → 加 IWDG；
- 手柄 Flash 已用 93%，字体表占大头 → 按需裁剪字库/U8g2 字形；
- 量产化还缺：上电自检（`WHO_AM_I`、编码器、无线）、故障码、电池电压监测与低电保护、EMC 加固。

---

## 12. 文档

| 文件 | 内容 |
| --- | --- |
| [`phc/日志.md`](phc/日志.md) | 开发踩坑日志：姿态解算进化史、dt 为何 153 ms、接线事故 |
| [`phc/VOFA蓝牙调试指南.md`](phc/VOFA蓝牙调试指南.md) | 蓝牙 + VOFA+ 联调、波形通道说明、在线调参命令 |

---

## 参考

- 江协科技 STM32 教程（外设驱动与平衡车主线思路）
- FreeRTOS 官方文档 / `heap_4` 与栈溢出检查实现
- STM32F103 参考手册 RM0008、MPU6050 寄存器手册、TB6612FNG 数据手册

## License

本仓库为个人学习与求职作品，代码可自由参考学习。如需正式开源协议，建议补充 MIT License。
