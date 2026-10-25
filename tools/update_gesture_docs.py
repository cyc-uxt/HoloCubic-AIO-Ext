import io

p = r'E:\VS_embedded\VS_ESP32\S3-25.4mm_AIO_1.0\README_DEEPSEEK.md'
s = io.open(p, encoding='utf-8').read()
start = s.index('| 手势 | 行为 |')
end = s.index('四页：', start)
new = '''| 手势 | 行为 |
|---|---|
| 左倾 / 右倾 | 上一页 / 下一页；底部横条出现，小球水平滑到端点再回中 |
| 上倾 / 前倾 | 横条隐藏，小球原地放大，模拟向前 |
| 下倾 / 后仰 | 横条隐藏，小球原地缩小，模拟向后；按住约 1.6 s 退出 APP |
| 摇晃 | 立即刷新 UI |
| 30 秒无操作 | 关背光，手势唤醒 |

### 防抖和底部指示条

- 一次倾斜只允许一个动作：方向撤销 **600 ms** 后才重新上膛；
- 两次动作至少间隔 **1000 ms**；
- 左倾加 **260 mg ≈ 15°** 死区，避免轻微晃动触发；
- 左右翻页：横条 + 小球水平滑动（300 ms 到端点，停 100 ms，300 ms 回中）；
- 前后运动：横条隐藏，小球原地放大/缩小（同样 300/100/300 ms），**不缩放页面内容**；
- 底部指示条默认隐藏，动作后约 900 ms 自动隐藏；
- 小球/横条位置和尺寸在 `src/app/deepseek/deepseek_gui.c` 里调整；
- 防抖参数在 `src/app/deepseek/deepseek.cpp` 顶部：

```c
#define DEEPSEEK_GESTURE_REARM_MS 600UL
#define DEEPSEEK_GESTURE_COOLDOWN_MS 1000UL
#define DEEPSEEK_RETURN_HOLD_MS 1600UL
#define DEEPSEEK_LEFT_DEADZONE_MG 260
```

'''
s = s[:start] + new + s[end:]
io.open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('docs updated')
