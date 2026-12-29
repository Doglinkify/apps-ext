# swllm.cpp for DoglinkOS-2nd

DoglinkOS-2nd 用户态 GGUF 推理。已在官方 **v1.4.1** 镜像和 QEMU **10.0.13** 上验证：从系统 Shell 启动，加载真实量化模型，生成 64 个 token。生成文本与 Linux CPU 参考输出逐字节一致，应用随后正常返回 Shell。没有重建或修改内核、系统调用 ABI 或官方启动镜像。单 vCPU、TCG、512 MiB 的这次测试中，生成阶段耗时 42.14 秒（约 1.52 token/s，不含加载、预填充，也不代表真机性能）。

## 构建

从 `apps-ext` 仓库根目录进入 `swllm/`，下文命令均在该目录运行。需要 x86-64 Linux 上的 GCC/G++、GNU libstdc++ 开发文件和 Make；不需要 `x86_64-dlos-g++`、`dins-libc`、Rust 或 Cargo。ELF 使用本项目的用户态入口和运行时，只链接所需的 C++ 辅助代码，不链接 Linux libc 或动态加载器。CPU 基线是 x86-64/SSE2，不要求 AVX。

```sh
make -f doglink/Makefile MODEL_PATH=/llm/model.gguf PROMPT='Once upon a time'
```

输出为 `build/doglink/swllm-doglink`。使用 CMake 也可以：

```sh
cmake -S . -B build/doglink-cmake -DDOG_LINKOS=ON \
  -DDOGLINK_MODEL_PATH=/llm/model.gguf '-DDOGLINK_PROMPT=Once upon a time'
cmake --build build/doglink-cmake -j2
```

当前 guest 启动 ABI 不传 `argv`；模型路径和提示词在构建时设定。不指定时，默认值为 `/res/model.gguf` 和 `Hello from DoglinkOS`。

## 在官方镜像中重跑

准备 [DoglinkOS-2nd v1.4.1 官方镜像](https://github.com/Doglinkify/DoglinkOS-2nd/releases/tag/v1.4.1) 和 [TinyLlama Stories 15M Q4_0](https://huggingface.co/ggml-org/models/blob/main/tinyllamas/stories15M-q4_0.gguf)。本次使用的文件 SHA-256：

```text
8ee0f2117e1ab84d0c23120a84fc40083a53c8db0cb07c42607566e8889e0363  DoglinkOS-2nd.img
66967fbece6dbe97886593fdbb73589584927e29119ec31f08090732d1861739  stories15M-q4_0.gguf
```

使用 `sgdisk`（`gdisk` 软件包）和 `mtools` 将应用和模型放入一块新的 GPT/FAT 数据盘。需要 QEMU、OVMF 和 Python 3；全程不需要 root。

```sh
bash doglink/make-payload.sh build/doglink/swllm-doglink \
  /path/to/stories15M-q4_0.gguf build/doglink/payload.img
python3 -I doglink/smoke-test.py /path/to/DoglinkOS-2nd.img build/doglink/payload.img
```

默认使用 `PATH` 里的 `qemu-system-x86_64` 和 `/usr/share/OVMF` 下的 4M 固件。固件在其他目录时设置 `OVMF_DIR`；使用手动解压的 QEMU 则设置 `QEMU_ROOT`。脚本使用临时 OVMF 变量文件、禁用网络，并以快照方式打开两块磁盘。

也可手动启动并在 DoglinkOS Shell 中运行：

```sh
bash doglink/run-qemu.sh /path/to/DoglinkOS-2nd.img \
  -drive if=none,format=raw,id=payload,file=build/doglink/payload.img \
  -device ide-hd,drive=payload,bus=ahci.1
```

```text
mount ahci 1 0 /llm/
/llm/swllm
```

### 与宿主输出对照

用上游 Linux CLI 产生同一贪婪采样的参考文本，然后用 `--expected` 比较 guest 的生成文本。测试同时检查生成结束后是否返回 DoglinkOS Shell。

```sh
cmake -S . -B build/host -DDOG_LINKOS=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build/host -j2
build/host/swllm -m /path/to/stories15M-q4_0.gguf -p 'Once upon a time' \
  -n 64 -t 0 --seed 1 --repeat-penalty 1 --no-repeat-ngram 0 --no-chat-template \
  > build/host/stories.out
python3 -I doglink/smoke-test.py /path/to/DoglinkOS-2nd.img build/doglink/payload.img \
  --expected build/host/stories.out
```

## 范围

- 保留上游 CPU 量化权重路径、Tokenizer、Transformer、KV cache 和采样器。v1.4.1 和主线共有的文件打开、定位、定长读取与关闭接口足以加载 GGUF；无新增系统调用。
- 当前 guest 入口为单进程、单线程、固定提示的 GGUF CLI。不包含 GPU 后端、OpenMP、HTTP/UPnP 和 Hugging Face 目录直载。未验证全部 GGUF 模型或真实硬件性能。
- GGUF 权重读入内存，需另外留出模型元数据、KV cache 及内核内存。测试使用 512 MiB guest 内存；测试磁盘的尺寸与模型大小相关。

## 上游与许可证

基于 [shenwenAI/swllm.cpp](https://github.com/shenwenAI/swllm.cpp/tree/e23369afee4ca7ce42f957017b72f1d7a030c861) 的 Apache-2.0 源码。本目录的移植改动包括 DoglinkOS 文件读取和无异常解析、独立用户态启动/运行时、确定性采样与构建和测试脚本；Linux CPU 版本保留作对照。

本程序按 [Apache License, Version 2.0](LICENSE) 分发。模型权重、DoglinkOS 启动镜像和 QEMU 不随本目录分发，分别适用各自的许可证。
