# libtas · 轻量流式音频处理库

[English](README.md) · [参与开发](CONTRIBUTING.md) · [变更记录](CHANGELOG.md)

libtas 用 C11 实现，面向需要控制内存用量的 MCU 和主机应用。**一次处理一帧，一个节点完成一种操作，应用决定如何组合。** 每个节点检查输入格式，保存自己的状态，并把输出格式交给下一个节点。

单麦录音可以只加 AGC。双麦录音可以先估计时差并合并为单声道，再按需要加高通、降噪、AGC、限幅和编码。采集设备和传输方式由应用选择。

## 从一条单麦管线开始

下面的函数只在启动时调用一次。每个录音流使用独立的管线。

```c
#include <tas/pipeline.h>

int start(struct tas_pipeline *p)
{
    int rc = tas_pipeline_init(p, TAS_FMT_PCM16, 16000, 1, NULL, 0);
    if (rc) return rc;
    rc = tas_add_agc(p, 6000, 200, 4096);
    if (!rc) rc = tas_pipeline_alloc(p);
    if (rc) tas_pipeline_free(p);
    return rc;
}
```

每帧调用 `tas_pipeline_process_stream`，结束时调用 `tas_pipeline_free`。管线 API 的长度单位是**字节**。输入须按 int16_t 对齐。输出指针仅借用到下次处理、重新配置、封装结束、重置或释放。同一条管线需串行访问。要保留结果，可以用 `tas_pipeline_process_frame` 复制到自己的缓冲区。

[双麦录音示例](examples/record.c) 展示了完整循环，[编码示例](examples/encode.c) 展示了怎样接入 Opus 和 Ogg。处理顺序写在应用里。

| 节点 | 格式 | 处理方式 |
| --- | --- | --- |
| [mic_merge](src/ops/op_mic_merge.c) | 双声道 → 单声道 | 可选对齐，取前 5 ms 估计左右声道 −1、0、+1 个采样点的时差，适合近距离双麦 |
| [highpass](src/ops/op_highpass.c) | 单声道 | 一阶高通，去除直流分量，截止频率约 100 Hz |
| [ns](src/ops/op_ns.c) | PCM16 | 可选 SpeexDSP 降噪。旧双声道模式会混成单声道再复制到两路 |
| [agc](src/ops/op_agc.c) | 单声道 | 按峰值包络调节增益，缓慢恢复，限制突发峰值。示例目标峰值为 6000，门限为 200，最大增益 Q8 值 4096 代表 16 倍 |
| [limiter](src/ops/op_limiter.c) | 单声道 | 从幅值 26000 起平滑限幅，无历史状态 |
| [resample](src/ops/op_resample.c) | PCM16 | 保存跨帧相位和上一个采样点，线性插值。对混叠敏感的降采样需要前置低通滤波 |
| opus_enc、ogg_mux | PCM16 → Opus → Ogg | libopus 编码，库内封装 Ogg。最后调用 tas_ogg_finalize 写入尾页 |

四个整数处理节点 mic_merge、highpass、agc 和 limiter 当前支持 **16 kHz、20 ms、PCM16**，每声道每帧 320 个样本。已有的 tas_ns_set_agc 仅控制 SpeexDSP 自带的 AGC，部分后端不支持。使用独立 AGC 时保持后端 AGC 关闭，避免两次调节增益。

## 编译和试用

默认构建需要 CMake 3.21 及以上和 C11 编译器。安装 Python 3 后会额外运行命令行测试。

```sh
cmake -S . -B build
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/tas-record < stereo.pcm > mono.pcm
```

输入为本机字节序的 16 kHz 有符号 PCM16 裸流，左右交错，不带 WAV 头。输出为同采样率的单声道裸流。最后不足整帧时会补零处理，再裁剪到原长度。

在 Debian 或 Ubuntu 上可以启用降噪、编码和解码时长测试。

```sh
sudo apt-get install pkg-config libspeexdsp-dev libopus-dev ffmpeg
cmake -S . -B build-all -DTAS_WITH_SPEEXDSP=ON -DTAS_WITH_OPUS=ON
cmake --build build-all --parallel
ctest --test-dir build-all --output-on-failure
./build-all/tas-record --denoise < stereo.pcm > mono.pcm
./build-all/tas-encode < stereo.pcm > recording.ogg
```

tas-encode 要求输入长度为 1280 字节的整数倍，启用 SpeexDSP 的构建会自动加入降噪。可用 `cmake --install build --prefix "$HOME/.local"` 安装。其他 CMake 项目通过 `find_package(tas CONFIG REQUIRED)` 引入并链接 `tas::tas`。

## MCU 内存与裁剪

- **使用管线**时，创建节点需要堆内存。启动前调用 tas_pipeline_alloc，管线最多预留两块交替使用的帧缓冲。双麦合并后的高通、降噪、AGC 和限幅可以复用同一块 640 字节单声道工作区。输入缓冲、节点、栈、降噪和编码状态另计。
- **直接调用算法**时，使用 [tas/dsp.h](include/tas/dsp.h) 中的函数，由调用方保存状态。[Zephyr 示例](examples/zephyr/src/main.c) 将双声道输入原地压缩为单声道。在 nRF5340 应用核交叉编译的 ELF 中，输入数组占 1280 字节，AGC 状态占 16 字节，高通状态占 4 字节。该示例关闭堆、降噪和编码，使用合成脉冲。
- **使用 Zephyr 环形缓冲**时，按整帧倍数分配对齐的字节缓冲，由单一消费者读取。数据不足一帧返回 -EAGAIN 并保留数据，单帧跨越缓冲区结尾返回 -ENOTSUP。

在已配置好 Zephyr 的环境中可以构建开发板示例和模拟测试。

```sh
west build -p always -b nrf5340dk/nrf5340/cpuapp -d build-arm examples/zephyr
ZEPHYR_TOOLCHAIN_VARIANT=host cmake -G Ninja -S tests -B build-sim -DBOARD=native_sim/native/64
cmake --build build-sim --parallel
./build-sim/zephyr/zephyr.exe
```

启用 CONFIG_LIBTAS。只调用算法时设 CONFIG_LIBTAS_PIPELINE=n。CONFIG_LIBTAS_MIC_MERGE、CONFIG_LIBTAS_HIGHPASS、CONFIG_LIBTAS_AGC 和 CONFIG_LIBTAS_LIMITER 可以分别裁剪。启用 CONFIG_LIBTAS_NS 或 CONFIG_LIBTAS_OPUS 时，应用需提供对应头文件和库。

当前算法采用标量 C 实现。尚未验证 Arm Helium 加速、实机耗时或真实录音的听感提升。

## 许可证

项目采用 [Apache-2.0](LICENSE)。可选依赖遵循各自的许可证。
