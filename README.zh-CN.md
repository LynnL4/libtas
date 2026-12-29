# libtas · 面向 MCU 的流式语音处理库

[English](README.md) · [参与开发](CONTRIBUTING.md) · [变更记录](CHANGELOG.md)

libtas 用 C11 实现。应用描述输入格式，按需串接节点，再逐块送入音频。每个节点校验输入、持有自己的状态，并把输出格式交给后续节点。可以在裸机、Zephyr 和主机上使用同一组整数算法。

- **单麦录音**可以只接高通、活动检测和 AGC。
- **双麦录音**可以在 remix 内估计两路时差，直接混成单声道，再降噪和编码。
- **多路采集**可以通过矩阵选取、交换、复制或混合任意输入声道，再单独改变采样率和位宽。

## 从四路采集到两路输出

下面的例子采用 48 kHz、四路交错 PCM16，每路每块 480 点。把第 1、3 路等权混到左声道，第 2、4 路混到右声道，再转成 16 kHz。每次输入 3840 字节，输出 640 字节。

```c
#include <tas/pipeline.h>

static struct tas_pipeline stream;
static _Alignas(struct tas_base_op) uint8_t storage[4096];

int start(void)
{
    struct tas_format fmt = {
        .fourcc = TAS_FMT_PCM16, .sample_rate = 48000,
        .channels = 4, .frame_samples = 480
    };
    const int16_t matrix[] = {
        8192,    0, 8192,    0,
           0, 8192,    0, 8192
    };
    struct tas_remix_config mix = {.matrix_q14 = matrix, .matrix_len = 8};
    int rc = tas_pipeline_init_format(&stream, &fmt);
    if (!rc) rc = tas_pipeline_set_arena(&stream, storage, sizeof storage);
    if (!rc) rc = tas_add_remix(&stream, 2, &mix);
    if (!rc) rc = tas_add_resample(&stream, 16000);
    if (!rc) rc = tas_pipeline_alloc(&stream);
    return rc;
}
```

启动时调用一次 start。每块使用 `tas_pipeline_process_stream(&stream, input, bytes, &written)`，只读取返回指针的前 written 字节。输出指针在下次处理、重新配置、封装结束、重置或释放时失效。要保留结果，可用 tas_pipeline_process_frame 复制到自己的缓冲区。一个流由一个消费者串行处理。结束后调用 tas_pipeline_free。

完整代码见[静态管线示例](examples/zephyr_pipeline/src/main.c)、[直接调用算法](examples/zephyr/src/main.c)、[主机录音](examples/record.c)和 [Ogg Opus 编码](examples/encode.c)。

## 格式和节点

输入使用交错排列。框架接受 **1–32 路、8–192 kHz、最长 120 ms** 的块，实际容量受 MCU 内存限制。可指定每路采样点数 frame_samples，或指定能换算出整数点数的 frame_ms。若同时指定，两者必须一致。简化入口 tas_pipeline_init 默认使用 20 ms，不能整除时取最接近的整数点数。管线 API 的长度以字节为单位，PCM16 输入按 int16_t 对齐。

| 节点 | 用途与约束 |
| --- | --- |
| [convert](src/ops/op_convert.c) | 在无符号 U8、本机字节序有符号 PCM16、紧凑 S24LE 和 S32LE 间转换。缩窄位宽时舍弃低位 |
| [remix](src/ops/op_remix.c) | PCM16 的 N 路到 M 路矩阵混音，支持原地扩展和压缩。可选双路时差校正 |
| [resample](src/ops/op_resample.c) | PCM16 线性插值，保留跨块相位和每路历史。需要抑制混叠时，降采样前需做低通滤波 |
| [highpass](src/ops/op_highpass.c) | 各声道独立的一阶高通，可配置截止频率 |
| [vad](src/ops/op_vad.c) | 比较整块均方能量和 RMS 门限，支持延迟关闭。tas_vad_get 读取峰值、均方值和活动状态。大音量非语音也可能触发 |
| [agc](src/ops/op_agc.c) | 共享增益保持声道间相对音量。目标和门限用 PCM 幅值表示，最大增益 Q8 值 4096 代表 16 倍 |
| [volume](src/ops/op_volume.c) | tas_volume_set 在下一块内渐变到新增益，256 代表原始音量 |
| [limiter](src/ops/op_limiter.c) | 幅值超过 26000 后平滑限幅 |
| [ns](src/ops/op_ns.c) | 可选 SpeexDSP 降噪，固定 10–60 ms、最高 48 kHz，每声道独立状态。单声道输出场景可先混音来减少内存 |
| opus_enc、ogg_mux | 可选 libopus 编码，内置 Ogg 封装。编码接受单、双声道以及 8、12、16、24、48 kHz 的固定 10、20、40、60 ms 块。最后调用 tas_ogg_finalize |

整数处理节点以 PCM16 为工作格式，其他位宽用 convert 接入。重采样比不能整除时，结果长度会在相邻整数间变化，输出格式给出最大块容量。始终使用实际返回长度。例如 44.1 kHz 每块 256 点转到 16 kHz，每路输出 92 或 93 点。接固定帧长编码器前应先在应用层重新分帧。

### 混音和时差校正

矩阵每行对应一个输出声道，每列对应一个输入声道。Q14 值 16384 代表权重 1，8192 代表 0.5，支持负数。节点复制配置和矩阵。传 NULL 时，同声道数直通，多转一取平均，一转多复制。其他布局需要明确给出矩阵。

对于两路相关的麦克风信号，可以设置搜索半径。以下代码替换前例中的混音设置，适用于双声道输入。

```c
struct tas_remix_config mix = {.max_lag = 2};
int rc = tas_add_remix(&stream, 1, &mix);
```

max_lag 默认是 0，关闭估计。开启后在 ±1 至 ±8 个采样点内搜索，计算去直流后的相关性，低置信度时沿用前一块的时差。用短历史缓冲延迟较早的声道，直接写单声道输出。它适合相关信号的整数采样点对齐。独立节目声道应保留默认设置。

## MCU 内存

- 用 tas_pipeline_set_arena 在添加节点前提供对齐的连续内存。内置 PCM 节点、状态和至多两块工作缓冲都来自这里。容量不足返回 -ENOSPC。tas_pipeline_alloc 后拓扑固定，tas_pipeline_reset 可清空并复用。arena_used 表示已占用字节数。
- 以 16 kHz 双转单、20 ms、混音 → 高通 → 活动检测 → AGC → 限幅为例，[静态管线](examples/zephyr_pipeline) 在 nRF5340 应用核交叉编译中预留 1152 字节工作内存，管线对象 128 字节，输入 1280 字节。五个节点复用 640 字节单声道缓冲，这部分已计入工作内存。
- [直接调用算法](include/tas/dsp.h) 可省去管线对象。相同平台的示例原地复用 1280 字节输入，算法状态共 36 字节。以上为 ELF 符号大小，未计栈和系统开销。
- 普通构建也可由库在初始化时申请内存，或用 tas_pipeline_set_buffers 单独提供帧缓冲。SpeexDSP、编码、封装和文件节点需使用普通模式，内存另计。

## 构建

默认需要 C11 编译器和 CMake 3.21 以上版本。Python 3 用于运行命令行测试。裸机可使用以下配置关闭堆、计时、日志和外部后端。交叉编译时另传工具链文件并关闭主机测试。

```sh
cmake -S . -B build-static -DTAS_STATIC_ONLY=ON
cmake --build build-static --parallel
ctest --test-dir build-static --output-on-failure
```

主机演示使用 16 kHz 双声道交错 PCM16 裸流，输出单声道 PCM16。tas-record 支持可选的 --align 参数，末尾不足一块时补零处理再裁剪。tas-encode 要求完整的 1280 字节输入块。

```sh
cmake -S . -B build
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/tas-record --align < stereo.pcm > mono.pcm
```

在 Debian 或 Ubuntu 上可以启用可选后端和 FFmpeg 解码验证。

```sh
sudo apt-get install pkg-config libspeexdsp-dev libopus-dev ffmpeg
cmake -S . -B build-all -DTAS_WITH_SPEEXDSP=ON -DTAS_WITH_OPUS=ON
cmake --build build-all --parallel
ctest --test-dir build-all --output-on-failure
./build-all/tas-record --align --denoise < stereo.pcm > mono.pcm
./build-all/tas-encode < stereo.pcm > recording.ogg
```

Zephyr 工程启用 CONFIG_LIBTAS，可通过 [Kconfig](Kconfig) 分别裁剪节点。只调用算法时设 CONFIG_LIBTAS_PIPELINE=n。启用外部后端需由应用提供库和头文件。使用字节环形缓冲时，按整帧倍数分配，单一消费者读取。数据不足一帧时返回 -EAGAIN，单帧跨越缓冲区结尾返回 -ENOTSUP。

```sh
west build -p always -b nrf5340dk/nrf5340/cpuapp -d build-arm examples/zephyr_pipeline
ZEPHYR_TOOLCHAIN_VARIANT=host cmake -G Ninja -S tests -B build-sim -DBOARD=native_sim/native/64
cmake --build build-sim --parallel
./build-sim/zephyr/zephyr.exe
```

算法采用标量 C。实机耗时、Arm Helium 加速和真实录音听感仍需验证。项目使用 [Apache-2.0](LICENSE)，可选依赖遵循各自的许可证。
