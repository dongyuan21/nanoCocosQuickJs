# nanoCocosQuickJs

面向 8×8 方块拼图的轻量原生游戏引擎工程。目标是在 Cocos 3.8 的原生绑定上接入 quickjs-ng，同时控制引擎下载量和每款游戏的资源下载量。当前实现了宿主字节码编译器、原生字节码执行入口和 arm64 体积实验。Cocos JSB 接入与可安装 APK 待实现。

## 已测结果

Android NDK r27d（27.3.13750724），arm64-v8a，API 24，Release。宿主编译器保留源码解析器，Android 播放端关闭解析器。通过 Git 子模块固定 quickjs-ng v0.18.0（d7215b0）与 Cocos v3.8.8（411f98d）。基线仅涉及当前仓库的原创单屏拼图《泊格》。

| 对象 | 原始字节 | Brotli 11 字节 |
| --- | ---: | ---: |
| 同一套落子、消除和计分规则，Terser 压缩的 JS | 557 | 320 |
| 由上一行 JS 编译的 QuickJS 字节码，剥离源码和调试信息 | 947 | 664 |
| 可玩的单文件 H5，包含上述规则、显示和输入 | 2,158 | 1,026 |
| Android 字节码执行库 libcqj_vm.so | 657,608 | 251,628 |

Brotli 列是逐个文件离线压缩的响应体大小。H5 基线没有外部资源。原生执行库只负责运行脚本，尚不包含 Cocos 渲染、输入、JNI 或 APK 容器。实际首装下载量需要在相同玩法、视听效果和交互功能下，用最终分发包重新测量。目前同规则的字节码比 JS 多 344 个压缩字节。

| Android 构建 | libqjs.a 原始字节 | 链接并剥离后的 VM .so 原始字节 |
| --- | ---: | ---: |
| -Os，函数与数据分节，链接时清理 | 1,315,470 | 657,608 |
| 相同配置加 Release LTO | 1,211,390 | 656,080 |

第一阶段的静态库预算按严格小于 450,000 B 执行。两种构建也均超过 450 KiB。按项目验收顺序，后续 Cocos 绑定尚未开始。帧率、PSS、APK 大小及启动耗时均待真机验证。

## 构建和复测

需要 Linux 或 macOS 宿主、CMake 3.20+、C 编译器、Python 3、Node.js/npm，以及 Android NDK r27d。上述数字在 Linux x86-64 测得。只复测当前阶段时初始化 quickjs-ng 即可；要检查 Cocos 绑定，再初始化 upstream/cocos-engine。

```sh
git submodule update --init --depth 1 native/external/sources/quickjs-ng
cmake -S . -B build/host -DCMAKE_BUILD_TYPE=Release
cmake --build build/host --parallel
ctest --test-dir build/host --output-on-failure

cmake -S . -B build/android -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-24
cmake --build build/android --target cqj_vm --parallel

npm ci --prefix tools
node tools/measure.mjs
node tools/measure.mjs --check
```

测量脚本运行相同落子回放，验证两端的越界、占位、消除和计分，生成 build/measure/index.html、rules.jsc 和 sizes.json。直接打开 HTML 即可试玩。最后一条命令在静态库超预算时退出 1。复测 LTO 可另建 build/android-lto，在相同的 CMake 配置命令中追加 -DCMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE=ON，并通过 CQJ_ANDROID_BUILD 指定对应构建目录。

可在宿主单独构建无源码解析器的执行器，验证 Release 播放模式下的字节码兼容性。

```sh
cmake -S . -B build/host-player -DCMAKE_BUILD_TYPE=Release -DCQJ_BYTECODE_ONLY=ON
cmake --build build/host-player --target cqj-run --parallel
CQJ_TEST_PLAYER="$PWD/build/host-player/cqj-run" node tools/measure.mjs
```

## 引擎边界

- tools/qjs-compile.c 生成单文件全局脚本字节码。编译失败保留上次成功产物。当前没有模块加载器。
- native/vm.c 提供单次执行的最小原生入口，消费项目自带字节码，限制堆和栈，并排空待执行任务。持续运行的场景生命周期、游戏帧循环和 Cocos 对象绑定属于后续阶段。
- upstream/cocos-engine 固定版本的 jswrapper 目录提供 napi 实现，可作为正式后端接入的结构参照。该版本没有 jsc 实现目录。quickjs-ng 对应版本提供 QJS_DISABLE_PARSER；没有可用于关闭 BigInt 的 CONFIG_BIGNUM 构建选项。
- 包体核算区分三项：同一规则或场景资源、引擎已安装后的新增游戏下载量、玩家首次安装并进入可玩状态的总下载量。引擎预置的规则、绘制和音效逻辑应计入引擎一侧。若两端都可复用同一种紧凑资源格式，两端都应允许使用。

[上游 Cocos 原生绑定](https://github.com/cocos/cocos-engine/tree/411f98df047c25902f93440d4b22925c2fb65461/native/cocos/bindings/jswrapper) · [quickjs-ng 源码与构建选项](https://github.com/quickjs-ng/quickjs/tree/d7215b0ad3fc2c562e8317fd9bca058fd4863804)
