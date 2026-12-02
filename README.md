# esp32s3_mic_test

Waveshare ESP32-S3-RLCD-4.2 开发板的最小双麦克风测试程序，基于 ESP-IDF 和 ES7210。

程序每秒打印两个实体麦克风的 RMS 和峰值，便于判断拾音是否正常：

```text
MIC1 RMS=   29 PEAK=  146 | MIC2 RMS=   31 PEAK=  156
MIC1 RMS=  805 PEAK= 3599 | MIC2 RMS=  519 PEAK= 2335
```

## 通道对应关系

ES7210 使用四路 TDM，程序读取全部四路后提取两个实体麦克风：

| TDM slot | 信号 |
| --- | --- |
| slot 0 | 实体 MIC1 / ADC1 |
| slot 1 | ADC3 / ES8311 AEC 参考 |
| slot 2 | 实体 MIC2 / ADC2 |
| slot 3 | ADC4 / AEC 参考 |

注意：TDM 顺序是 ADC1、ADC3、ADC2、ADC4，并不是 ADC1、ADC2、ADC3、ADC4。

## 构建与烧录

已使用 ESP-IDF v5.5.6 验证。

```bash
idf.py set-target esp32s3
idf.py build
idf.py -p COM4 flash monitor
```

将 `COM4` 替换为实际串口；Linux 通常使用 `/dev/ttyUSB0` 或 `/dev/ttyACM0`。退出串口监视器可按 `Ctrl+]`。

## 测试方法

1. 保持板子静止，观察两路底噪是否稳定。
2. 用相近音量分别贴近 MIC1、MIC2 的进音孔说话或轻敲孔边。
3. 对应通道的 RMS、PEAK 应明显升高；不要仅根据拿起或放下板子时产生的峰值判断。

如果某一路贴近测试仍始终只有底噪，而另一路响应正常，再检查该麦克风的进音孔、本体、焊接和局部线路。

硬件资料：[Waveshare ESP32-S3-RLCD-4.2](https://docs.waveshare.net/ESP32-S3-RLCD-4.2/)。
