# PetPomodoro 项目结构

基于 ESP32 的番茄钟宠物伴侣固件。

## 目录结构

```
PetPomodoro/
├── src/
│   ├── PetPomodoro.ino          # 主程序入口 (setup/loop + FreeRTOS 任务)
│   ├── config.h                 # 全局配置：引脚、参数、任务栈大小
│   ├── Pomodoro.h/cpp           # 番茄钟核心逻辑
│   ├── Pet.h/cpp                # 宠物精灵渲染
│   ├── Display.h/cpp            # LCD 显示驱动
│   ├── Input.h/cpp              # 旋转编码器 + 按键输入
│   ├── Feedback.h/cpp           # LED 环 + 蜂鸣器 + 舵机反馈
│   ├── Storage.h/cpp            # NVS 持久化存储
│   ├── LogtoAuthService.h/cpp   # Logto OAuth2 认证服务
│   └── LogtoDeviceFlow.h/cpp    # OAuth2 Device Flow 实现
├── README.md
└── docs/
    ├── architecture.md      # 系统架构
    ├── modules.md           # 模块说明
    ├── dataflow.md          # 数据流与事件流
    └── pinout.md            # 引脚分配表
```

## 快速导航

- [系统架构](architecture.md)
- [模块说明](modules.md)
- [数据流](dataflow.md)
- [引脚配置](pinout.md)
