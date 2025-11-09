/*
 * 贪吃蛇游戏 - 蓝牙遥控版本
 * 基于原始Snake.ino，只改输入方式
 * 
 * 硬件连接:
 * - HC-05D蓝牙模块 (波特率: 38400):
 *   RXD -> Arduino Pin 9 (软串口TX)
 *   TXD -> Arduino Pin 8 (软串口RX)
 *   VCC -> 5V
 *   GND -> GND
 * 
 * - OLED显示屏 (I2C, 128x64):
 *   SDA -> Arduino A4
 *   SCL -> Arduino A5
 *   VCC -> 5V
 *   GND -> GND
 * 
 * 按键控制:
 *   2: 向上
 *   8: 向下
 *   4: 向左
 *   6: 向右
 */

#include <Wire.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_GFX.h>
#include <SoftwareSerial.h>

Adafruit_SSD1306 OLED(128, 64, &Wire);  // 配置OLED屏幕
SoftwareSerial bluetooth(8, 9);  // 蓝牙串口 (RX=8, TX=9)

static const unsigned char PROGMEM body[] = {  // 蛇身体的像素
  0xF0, 0xF0, 0xF0, 0xF0,
};

int i;
bool gameOver = false;  // 游戏结束标志

struct Snake {  // 蛇的结构体
  int X[32];
  int Y[16];
  int len = 4;
  int dir;
} snake;

struct Food {  // 食物
  int X;
  int Y;
} food;

enum diraction {  // 方向
  UP,
  DOWN,
  RIGHT,
  LEFT,
};

//////////////////////////////////////////
void EatFood() {  // 吃食物
  if (food.X == snake.X[0] && food.Y == snake.Y[0]) {
    // random(0, 32)生成0-31，乘以4得到0-124（正确！）
    // random(0, 16)生成0-15，乘以4得到0-60（正确！）
    food.X = random(0, 32) * 4;
    food.Y = random(0, 16) * 4;
    snake.len++;
  }
}

bool CheckCollision() {  // 检测是否撞到自己
  for (i = 1; i < snake.len; i++) {
    if (snake.X[0] == snake.X[i] && snake.Y[0] == snake.Y[i]) {
      return true;
    }
  }
  return false;
}

void GameOverScreen() {  // 游戏结束界面
  OLED.clearDisplay();
  OLED.setTextSize(2);
  OLED.setCursor(10, 20);
  OLED.print("GAME OVER");
  OLED.setTextSize(1);
  OLED.setCursor(25, 45);
  OLED.print("Score: ");
  OLED.print(snake.len - 4);
  OLED.display();
  delay(3000);
  
  // 重启游戏
  gameOver = false;
  snake.len = 4;
  GameInit();
}

void Move() {
  OLED.clearDisplay();

  // 蛇的移动
  for (i = snake.len; i > 0; i--) {
    snake.X[i] = snake.X[i - 1];
    snake.Y[i] = snake.Y[i - 1];
    OLED.drawBitmap(snake.X[i], snake.Y[i], body, 4, 4, 1);
  }
  
  switch (snake.dir) {  // 判断蛇的运动方向
    case UP:
      snake.Y[0] -= 4;
      if (snake.Y[0] < 0) {
        snake.Y[0] = 60;  // 从顶部穿到底部（最大Y坐标是60）
      }
      break;
    case DOWN:
      snake.Y[0] += 4;
      if (snake.Y[0] > 60) {  // 修复：应该是>60而不是>=64
        snake.Y[0] = 0;
      }
      break;
    case RIGHT:
      snake.X[0] += 4;
      if (snake.X[0] > 124) {  // 修复：应该是>124而不是>=128
        snake.X[0] = 0;
      }
      break;
    case LEFT:
      snake.X[0] -= 4;
      if (snake.X[0] < 0) {
        snake.X[0] = 124;  // 从左边穿到右边（最大X坐标是124）
      }
      break;
  }

  // 检测碰撞
  if (CheckCollision()) {
    gameOver = true;
  }

  OLED.drawBitmap(food.X, food.Y, body, 4, 4, 1);  // 加载出食物
}

//////////////////////////////////////////
void GameInit() {  // 游戏初始化
  OLED.setTextColor(1);

  // 初始化蛇
  snake.dir = RIGHT;  // 设置蛇移动方向
  for (i = snake.len; i > 0; i--) {
    snake.X[i] = 16 - i * 4;
    snake.Y[i] = 0;
    OLED.drawBitmap(snake.X[i], snake.Y[i], body, 4, 4, 1);
  }
  
  // 初始化食物位置
  food.X = random(0, 32) * 4;
  food.Y = random(0, 16) * 4;
}

//////////////////////////////////////////
void setup() {
  Serial.begin(9600);
  Serial.println("=== 贪吃蛇蓝牙遥控 ===");
  
  OLED.begin(SSD1306_SWITCHCAPVCC, 0x3C);  // OLED初始化
  bluetooth.begin(38400);  // 蓝牙初始化
  randomSeed(analogRead(A0));  // 设置随机种子

  Serial.println("OLED和蓝牙已就绪");
  Serial.println("控制: 2上 8下 4左 6右");
  
  GameInit();  // 游戏初始化
}

// 读取按键并更新方向（防止反向移动）
void ReadInput() {
  // 读取蓝牙按键
  if (bluetooth.available()) {
    char key = bluetooth.read();
    if (key == '2' && snake.dir != DOWN) snake.dir = UP;
    if (key == '8' && snake.dir != UP) snake.dir = DOWN;
    if (key == '4' && snake.dir != RIGHT) snake.dir = LEFT;
    if (key == '6' && snake.dir != LEFT) snake.dir = RIGHT;
  }
  
  // 也可以用串口调试
  if (Serial.available()) {
    char key = Serial.read();
    if (key == '2' && snake.dir != DOWN) snake.dir = UP;
    if (key == '8' && snake.dir != UP) snake.dir = DOWN;
    if (key == '4' && snake.dir != RIGHT) snake.dir = LEFT;
    if (key == '6' && snake.dir != LEFT) snake.dir = RIGHT;
  }
}

//////////////////////////////////////////
void loop() {
  // 检查游戏是否结束
  if (gameOver) {
    GameOverScreen();
    return;
  }
  
  // 游戏速度延迟，在延迟期间持续读取按键（低延迟响应）
  unsigned long startTime = millis();
  const int gameSpeed = 180;  // 游戏速度（ms），从250降到180
  
  while (millis() - startTime < gameSpeed) {
    ReadInput();  // 在等待期间持续读取按键
    delay(10);    // 小延迟避免CPU占用过高
  }
  
  Move();  // 蛇移动
  EatFood();  // 蛇吃食物
  OLED.display();  // 输出缓存
}

