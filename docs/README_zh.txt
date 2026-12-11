Nica Controller - MOD Control Chain / Arduino Nano
===================================================

设备名称
--------
Nica Controller

硬件接口
--------
RS-485 / ISL83491：
  D0/RX  <- RO
  D1/TX  -> DI
  D2     -> DE（HIGH 发送，LOW 接收）
  /RE    -> 原有独立外部控制电路

控制接口（五路开关输入均为低电平触发，使用 INPUT_PULLUP）：
  A   Switch D3   LED D4
  B   Switch D5   LED D6
  C   Switch D7   LED D8
  D   Switch D11  LED D12
  T   Switch D9   LED D10
  EXP Analog A0

执行器名称与顺序
----------------
按创建顺序分配 actuator ID：
  A=0, B=1, C=2, D=3, T=4, EXP=5

A/B/C/D/T：
  均为普通独立开关，使用 CC_ACTUATOR_MOMENTARY，支持 TOGGLE / TRIGGER。
  T 与其他四个开关完全相同，不是 Tap Tempo。
  每个开关最多一个 assignment。

EXP：
  使用 CC_ACTUATOR_CONTINUOUS，A0 的 ADC 读数映射为 0.0..1.0，支持 REAL / INTEGER。

LED 状态同步
------------
- CC_EV_UPDATE：Nano 本地开关或 EXP 改变后触发。
- CC_EV_HOST_UPDATE：MOD 主机通过 CC_CMD_SET_VALUE 改变参数后触发。
- 五路 LED 分别根据对应开关 assignment.value 亮灭。
- 网页操作和 Nano 本地按键操作均会更新对应 LED。
- 某个开关取消分配时，对应 LED 熄灭。
- D13 板载 LED：任意一个控制项被分配时点亮。

LED 电气极性
------------
五路 LED 暂按已验证 v2 的 D12 接法，统一按低电平点亮处理：
  LOW = LED 亮，HIGH = LED 灭
如果新 PCB 的 LED 驱动电路是高电平点亮，需要将 updateSwitchLed() 中的输出逻辑反向，
并同步修改 clearAssignments() 中的 LED 熄灭电平。

内存配置
--------
CC_MAX_ACTUATORS = 6
CC_MAX_ASSIGNMENTS = 1（每个 actuator 最多一个分配，总容量为 6）
CC_UPDATES_FIFO_SIZE = 8
CC_MAX_OPTIONS_ITEMS = 0
OLED 不初始化、不使用 Wire/U8g2，以节省 Flash 和 SRAM。

编译与接线注意事项
------------------
Arduino IDE 选择 Arduino Nano / ATmega328P。
D0/D1 用于 RS-485，不可同时作为 USB 串口监视器使用。
五路开关使用 INPUT_PULLUP，按钮另一端接 GND。
A0 表达踏板输入须保持在 Nano ADC 允许的 0..5V 范围内。

本工程基于已验证的 Nano_CC_Register_HostSync_v2 通信逻辑扩展五路开关和一路 EXP。

表情踏板校准功能（新增）
------------------------
1. 正常使用时，上电前保持 D9 为高电平。程序会从 Nano 内部 EEPROM 读取上次保存的 A0 校准范围。
2. 需要校准时，断电；按住 D9（低电平）再上电，进入校准模式。
3. 在校准模式下，将表情踏板从最小位置缓慢踩到最大位置，并往返几次，确保 A0 的最小/最大电压都被采集到。
4. 松开 D9，再次按下 D9。程序会把采集到的最小值和最大值写入 EEPROM，并自动退出校准模式。
5. 后续正常启动时，A0 会按保存的范围映射为 0.0～1.0。

注意：校准时 D9 暂时不作为 T 开关使用；用于结束校准的那次按压也不会触发 T。
校准范围至少需要相差 10 个 ADC 计数，否则本次数据不会覆盖 EEPROM 中原有的有效校准值。
EEPROM 校准记录使用地址 0 起始的少量空间；本固件其他功能没有使用该区域。
