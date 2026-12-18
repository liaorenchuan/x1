// dht11.h
// 简易 DHT11 温湿度传感器驱动（单总线），参考套件例程改写
#pragma once
#include <Arduino.h>

// 初始化 DHT11 引脚（内部上拉），等待 1 秒稳定并尝试读取一次
// 返回 true 表示第一次读取成功
bool dht11Init(uint8_t pin);

// 读取一次温湿度
//   tempC   : 温度（摄氏度，整数）
//   humiPct : 相对湿度（百分比，整数）
// 返回 true 表示读取成功且校验通过
bool dht11Read(uint8_t pin, int *tempC, int *humiPct);
