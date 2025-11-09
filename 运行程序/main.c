#include <stdio.h>
#include <stdbool.h>
#include "embARC.h"
#include "embARC_debug.h"
#include "dev_gpio.h"
#include "dev_pinmux.h"
#include "dev_uart.h"

// ═══════════════════════════════════════════════════════════════
//          4x4矩阵键盘 + HC-05D蓝牙控制
// ═══════════════════════════════════════════════════════════════
//
// 硬件连接：
//   行线（输入，需要1kΩ下拉电阻）：
//     IO0 ──┬── 矩阵键盘Row1
//           │
//         1kΩ
//           │
//          GND
//     
//     IO1 ── 矩阵键盘Row2 + 1kΩ下拉
//     IO2 ── 矩阵键盘Row3 + 1kΩ下拉  
//     IO3 ── 矩阵键盘Row4 + 1kΩ下拉
//
//   列线（输出，不需要电阻）：
//     IO4 ── 矩阵键盘Col1
//     IO5 ── 矩阵键盘Col2
//     IO6 ── 矩阵键盘Col3
//     IO7 ── 矩阵键盘Col4
//
//   HC-05D蓝牙模块（PMOD_C）：
//     VCC  → B6 (3.3V)
//     GND  → B5
//     TXD  → B3 (uart1_rxd)
//     RXD  → B2 (uart1_txd)
//
// 键盘布局：
//     Col1  Col2  Col3  Col4
//      ↓     ↓     ↓     ↓
// Row1→[1]  [2]  [3]  [A]
// Row2→[4]  [5]  [6]  [B]
// Row3→[7]  [8]  [9]  [C]
// Row4→[*]  [0]  [#]  [D]
//
// ═══════════════════════════════════════════════════════════════

DEV_GPIO_PTR gpio_rows;    // IO0-IO3 (输入)
DEV_GPIO_PTR gpio_cols;    // IO4-IO7 (输出)
DEV_UART_PTR uart_bt;      // 蓝牙串口

#define ROW_MASK   0x0F    // IO0-IO3 (bit 0-3)
#define COL_MASK   0x0F    // IO4-IO7 (bit 0-3 in gpio8b_2)

// 初始化蓝牙UART
static void bt_init(uint32_t baud)
{
	io_pmod_config(PMOD_C, PMOD_UART, IO_PINMUX_ENABLE);
	uart_bt = uart_get_dev(DFSS_UART_1_ID);
	if (uart_bt) {
		int32_t er = uart_bt->uart_open(baud);
		if (er == E_OK) {
			EMBARC_PRINTF("✓ 蓝牙UART初始化成功 (38400)\r\n");
		} else if (er == E_OPNED) {
			uart_bt->uart_control(UART_CMD_SET_BAUD, (void *)baud);
			EMBARC_PRINTF("✓ 蓝牙UART重新配置 (38400)\r\n");
		}
		uart_bt->uart_control(UART_CMD_FLUSH_OUTPUT, NULL);
		uart_bt->uart_control(UART_CMD_ABORT_RX, NULL);
		board_delay_ms(10, 0);
	}
}

// 发送按键到蓝牙
static void bt_send_key(uint8_t key_num)
{
	if (!uart_bt) return;
	
	// 贪吃蛇游戏按键映射 (2=上, 8=下, 4=左, 6=右)
	char cmd;
	const char* key_name = "";
	
	switch(key_num) {
		case 0:  cmd = '1'; key_name = "1"; break;
		case 1:  cmd = '2'; key_name = "2[上]"; break;  // 上
		case 2:  cmd = '3'; key_name = "3"; break;
		case 3:  cmd = 'A'; key_name = "A"; break;
		case 4:  cmd = '4'; key_name = "4[左]"; break;  // 左
		case 5:  cmd = '5'; key_name = "5"; break;
		case 6:  cmd = '6'; key_name = "6[右]"; break;  // 右
		case 7:  cmd = 'B'; key_name = "B"; break;
		case 8:  cmd = '7'; key_name = "7"; break;
		case 9:  cmd = '8'; key_name = "8[下]"; break;  // 下
		case 10: cmd = '9'; key_name = "9"; break;
		case 11: cmd = 'C'; key_name = "C"; break;
		case 12: cmd = '*'; key_name = "*"; break;
		case 13: cmd = '0'; key_name = "0"; break;
		case 14: cmd = '#'; key_name = "#"; break;
		case 15: cmd = 'D'; key_name = "D"; break;
		default: cmd = '?'; key_name = "?"; break;
	}
	
	// 只发送单个字符，不需要\r\n
	uart_bt->uart_write(&cmd, 1);
	uart_bt->uart_control(UART_CMD_FLUSH_OUTPUT, NULL);  // 确保立即发送
	
	EMBARC_PRINTF("✓ 按键 %s → 发送: %c\r\n", key_name, cmd);
}

// 初始化GPIO
static void io_init(void)
{
	EMBARC_PRINTF("\r\n开始初始化GPIO...\r\n");
	
	// 配置IO0-IO7为GPIO模式
	for (int i = 0; i <= 7; i++) {
		io_arduino_config(i, ARDUINO_GPIO, IO_PINMUX_ENABLE);
	}
	EMBARC_PRINTF("  → IO0-IO7配置为GPIO模式\r\n");

	// IO0-IO3 (行线，输入)
	gpio_rows = gpio_get_dev(DFSS_GPIO_4B2_ID);
	if (!gpio_rows) {
		EMBARC_PRINTF("✗ 无法获取gpio4b_2设备!\r\n");
		return;
	}
	
	int32_t r1 = gpio_rows->gpio_open(ROW_MASK);
	if (r1 == E_OK || r1 == E_OPNED) {
		gpio_rows->gpio_control(GPIO_CMD_SET_BIT_DIR_INPUT, (void*)(uint32_t)ROW_MASK);
		EMBARC_PRINTF("✓ IO0-IO3配置完成 (行线，输入)\r\n");
		EMBARC_PRINTF("  ⚠️ 注意：IO0-IO3必须接1kΩ下拉电阻到GND！\r\n");
	} else {
		EMBARC_PRINTF("✗ IO0-IO3打开失败: %d\r\n", r1);
	}

	// IO4-IO7 (列线，输出)
	gpio_cols = gpio_get_dev(DFSS_GPIO_8B2_ID);
	if (!gpio_cols) {
		EMBARC_PRINTF("✗ 无法获取gpio8b_2设备!\r\n");
		return;
	}
	
	int32_t r2 = gpio_cols->gpio_open(COL_MASK);
	if (r2 == E_OK || r2 == E_OPNED) {
		gpio_cols->gpio_control(GPIO_CMD_SET_BIT_DIR_OUTPUT, (void*)(uint32_t)COL_MASK);
		gpio_cols->gpio_write(0x00, COL_MASK);  // 初始全部低电平
		EMBARC_PRINTF("✓ IO4-IO7配置完成 (列线，输出)\r\n");
	} else {
		EMBARC_PRINTF("✗ IO4-IO7打开失败: %d\r\n", r2);
	}
	
	EMBARC_PRINTF("\r\nGPIO初始化完成！\r\n\r\n");
}

// 扫描一帧（逐列扫描）
static uint8_t scan_one_frame(void)
{
	uint8_t key = 0xFF;
	
	// 先将所有列设置为低电平
	gpio_cols->gpio_write(0x00, COL_MASK);
	board_delay_ms(2, 0);
	
	// 逐列扫描
	for (int c = 0; c < 4; c++) {
		// 设置当前列为高电平
		uint32_t cols = (1u << c);
		gpio_cols->gpio_write(cols, COL_MASK);
		board_delay_ms(3, 0);  // 稳定时间
		
		// 读取行线
		uint32_t rows = 0;
		gpio_rows->gpio_read(&rows, ROW_MASK);
		rows &= ROW_MASK;
		
		// 检查是否有按键按下
		if (rows != 0) {
			// 找到哪一行
			for (int r = 0; r < 4; r++) {
				if (rows & (1u << r)) {
					key = (uint8_t)(r * 4 + c);
					break;
				}
			}
			break;
		}
		
		// 恢复当前列为低电平
		gpio_cols->gpio_write(0x00, COL_MASK);
		board_delay_ms(1, 0);
	}
	
	return key;
}

int main(void)
{
	EMBARC_PRINTF("\r\n");
	EMBARC_PRINTF("╔═══════════════════════════════════════════════════╗\r\n");
	EMBARC_PRINTF("║   贪吃蛇游戏蓝牙遥控器 - 4x4矩阵键盘版    ║\r\n");
	EMBARC_PRINTF("╚═══════════════════════════════════════════════════╝\r\n");
	EMBARC_PRINTF("\r\n");
	EMBARC_PRINTF("贪吃蛇游戏控制布局：\r\n");
	EMBARC_PRINTF("        ↑\r\n");
	EMBARC_PRINTF("       [2]\r\n");
	EMBARC_PRINTF("   ← [4] [5] [6] →\r\n");
	EMBARC_PRINTF("       [8]\r\n");
	EMBARC_PRINTF("        ↓\r\n");
	EMBARC_PRINTF("\r\n");
	EMBARC_PRINTF("完整键盘布局：\r\n");
	EMBARC_PRINTF("  [1] [2↑] [3] [A]\r\n");
	EMBARC_PRINTF("  [4←] [5] [6→] [B]\r\n");
	EMBARC_PRINTF("  [7] [8↓] [9] [C]\r\n");
	EMBARC_PRINTF("  [*] [0] [#] [D]\r\n");
	EMBARC_PRINTF("\r\n");
	EMBARC_PRINTF("⚠️ 重要提醒：\r\n");
	EMBARC_PRINTF("  IO0-IO3（行线）必须接1kΩ下拉电阻到GND！\r\n");
	EMBARC_PRINTF("  否则会出现误触发！\r\n");
	EMBARC_PRINTF("\r\n");
	
	io_init();
	bt_init(38400);
	
	EMBARC_PRINTF("═══════════════════════════════════════════════════\r\n");
	EMBARC_PRINTF("系统就绪！开始扫描键盘...\r\n");
	EMBARC_PRINTF("═══════════════════════════════════════════════════\r\n\r\n");
	
	const int STABLE_COUNT = 2;    // 连续2次确认（更快响应）
	const int FRAME_DELAY = 8;     // 扫描间隔8ms（更快）
	const int REPEAT_DELAY = 100;  // 连续按键延迟100ms
	
	uint8_t last_confirmed = 0xFF;
	uint8_t candidate = 0xFF;
	int count = 0;
	
	while (1) {
		uint8_t k = scan_one_frame();
		
		// 去抖逻辑
		if (k == candidate) {
			if (k != 0xFF && count < STABLE_COUNT) {
				count++;
			}
		} else {
			candidate = k;
			count = (k == 0xFF) ? 0 : 1;
		}
		
		// 确认按下
		if (candidate != 0xFF && count >= STABLE_COUNT && last_confirmed == 0xFF) {
			bt_send_key(candidate);
			last_confirmed = candidate;
			
			// 等待松开（更快的响应）
			int wait_cycles = 0;
			int no_key_count = 0;
			const int MAX_WAIT = 150;  // 1.2秒超时
			
			while (wait_cycles < MAX_WAIT) {
				uint8_t r = scan_one_frame();
				if (r == 0xFF) {
					no_key_count++;
					if (no_key_count >= 2) {  // 连续2次确认松开
						break;
					}
				} else {
					no_key_count = 0;
				}
				wait_cycles++;
				board_delay_ms(FRAME_DELAY, 0);
			}
			
			// 重置状态
			candidate = 0xFF;
			count = 0;
			last_confirmed = 0xFF;
			board_delay_ms(REPEAT_DELAY, 0);  // 防止连续按键
		}
		
		board_delay_ms(FRAME_DELAY, 0);
	}
	
	return 0;
}
