// hello_test.ino
// 第一个测试程序:
//   1. 板载 LED(GPIO2)每 0.5 秒闪一次
//   2. 通过串口(CP2102/CH340)向电脑打印消息

void setup() {
  Serial.begin(115200);             // 打开串口
  pinMode(LED_BUILTIN, OUTPUT);     // DOIT ESP32 DEVKIT V1 上 LED_BUILTIN 是 GPIO2
  delay(2000);                      // 等串口稳定
  Serial.println();
  Serial.println("Hello! ESP32 DevKit V1 启动成功");
}

void loop() {
  digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));  // 翻转 LED 状态
  Serial.println("LED 闪了一下");
  delay(500);
}
