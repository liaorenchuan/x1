// gpio2_test.ino
// 只翻转 GPIO2，不使用串口，用来确认板子上是否有接在 GPIO2 的 LED。

void setup() {
  pinMode(2, OUTPUT);
}

void loop() {
  digitalWrite(2, HIGH);
  delay(500);
  digitalWrite(2, LOW);
  delay(500);
}
