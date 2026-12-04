# nanoCocosQuickJs

一个用于开发、导出和运行 2D 小游戏的 Cocos / QuickJS 原生引擎原型。游戏项目提供逻辑、画布尺寸和可选 PNG 精灵，导出器生成一个 `.cqj` 包。同一个播放器负责执行字节码、更新游戏、投递触摸事件和绘图。引擎源码没有游戏名、棋盘规则或示例关卡。

| 可运行的导出物 | 操作 | 覆盖的引擎能力 |
| --- | --- | --- |
| [Signal Garden](examples/exports/signal.cqj) · [项目](examples/signal) | 看完闪烁顺序再依次点按 | Cocos 原生矩形实例、触摸命中、状态切换 |
| [Ferry Light](examples/exports/paddle.cqj) · [项目](examples/paddle) | 按住并左右拖动挡板接住光点 | 按时间更新、连续输入、带透明度的 PNG 精灵 |

## 构建与导出

宿主开发环境需要 CMake 3.20+、C/C++17 编译器、Node.js/npm 和 Python 3。宿主实测环境为 Linux x86-64。CMake 默认获取 Cocos 3.8.8 所需的 Boost 1.78 头文件。已有本地副本时，可传入 `-DCQJ_BOOST_INCLUDE=/path/to/boost_1_78_0`。

```sh
git submodule update --init --depth 1 upstream/cocos-engine native/external/sources/quickjs-ng
npm ci --prefix tools
cmake -S . -B build/host -DCMAKE_BUILD_TYPE=Release
cmake --build build/host --parallel
ctest --test-dir build/host --output-on-failure

node tools/export.mjs examples/paddle build/games/paddle.cqj
build/host/native/player/cqj-preview build/games/paddle.cqj build/paddle.ppm <<'EVENTS'
pointer 28 100 1
frame 0.016
EVENTS
```

预览器与 Android 共用场景加载、脚本、输入和像素渲染代码。上述命令加载实际导出包，移动挡板，推进一帧，然后把结果写为 PPM 图片。导出器、宿主和 Android 使用同一个 quickjs-ng 子模块提交；更新该依赖后应重新生成字节码。

### 游戏项目接口

在 `scene.json` 指定逻辑分辨率、有序的经典脚本列表，以及可选的精灵名到 PNG 文件的映射。

```json
{"width":160,"height":120,"scripts":["game.js"],"sprites":{"beacon":"beacon.png"}}
```

```js
let x = 40;
globalThis.scene = {
    frame(dt) {
        x = (x + dt * 20) % stage.width;
        stage.rect(0, 0, stage.width, stage.height, 0x142939);
        stage.sprite('beacon', x, 50);
    },
    pointer(px, py, down) { if (down) x = px; }
};
```

`dt` 以秒计，单次更新上限为 0.1 秒。坐标原点为左上角。主指按下、拖动时 `down=true`，释放和取消时为 false。`new stage.Rect(x,y,w,h)` 创建 Cocos 原生矩形，支持 `contains(px,py)` 与可读写属性 `x`。引擎在脚本启动和每次回调后执行 Promise 待处理任务。当前的 `scene.json` 是本项目的导出格式，尚未接入 Creator 编辑器的场景序列化协议。

### Android arm64

使用 NDK r27d、Android 35 平台及 Build Tools 35。当前 Android 壳使用 NativeActivity，直接加载 APK 内的游戏包。打包脚本接受使用者自己的签名密钥。

```sh
cmake -S . -B build/android -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-24 -DANDROID_STL=c++_static
cmake --build build/android --target cqj --parallel
python tools/package-android.py build/games/paddle.cqj build/games/paddle.apk \
  --app-id org.nanocqj.paddle --label "Ferry Light" \
  --build-tools "$ANDROID_HOME/build-tools/35.0.0" \
  --android-jar "$ANDROID_HOME/platforms/android-35/android.jar" \
  --ndk "$ANDROID_NDK_HOME" --keystore /path/to/signing.keystore --alias mykey
```

测试构建也提供 Android 命令行回放器。以下命令在已连接的 arm64 Android 设备或模拟器中执行同一个导出包，并取回一帧，方便将脚本、输入和渲染问题与窗口生命周期分开定位。

```sh
cmake --build build/android --target cqj-preview --parallel
adb push build/android/native/player/cqj-preview /data/local/tmp/
adb push examples/exports/paddle.cqj /data/local/tmp/
adb shell chmod 755 /data/local/tmp/cqj-preview
adb shell 'echo "frame 0.1" | /data/local/tmp/cqj-preview /data/local/tmp/paddle.cqj /data/local/tmp/paddle.ppm'
adb pull /data/local/tmp/paddle.ppm build/android-paddle.ppm
```

在 API 25 arm64 模拟环境中分别回放了两个示例。挡板的拖动与一帧更新、记忆游戏的倒计时与一次正确点按，均得到与 Linux 宿主逐字节一致的 PPM 输出。

## 当前实现与验证范围

- **Cocos 后端**。复用锁定提交的 `se::Value`、`se::State`、`RefCounter`、`HandleObject` 和 `cc::Rect`。QuickJS 后端管理上下文、转换函数参数与返回值，实现了一个原生类的构造、属性、类型检查和 GC 终结回调。完整 SWIG 自动绑定、Cocos 原生场景图与 Creator 工程兼容仍在开发范围内。
- **游戏资源**。无图片时使用 CQJ1，将逻辑分辨率与字节码一起导出。含 PNG 时使用 CQJ2，离线解码 RGBA 并按图片选择原始像素或游程编码。播放器校验尺寸和段长，加载时解码一次，绘制时支持裁剪和透明混合。
- **验证**。宿主测试从真实游戏包检查像素、动画、触摸、状态变化与微任务，并创建 100,000 个原生矩形验证构造、属性访问和释放路径。另有源码执行与原生函数注册测试。Android 构建关闭源码解析器，仅打包 arm64 原生库和游戏资源。
- **开发边界**。当前渲染器是软件像素画布。音频、完整 JNI 业务桥、真机性能和大规模项目覆盖尚未验收。

早期 `tools/measure.mjs` 和 `benchmarks/tiles` 保留作脚本编码实验。其可玩 H5 使用另一套示例规则。与原生导出游戏比较整包体积时，应另建玩法、素材和交互一致的基线，并分别记录冷安装和引擎复用后的下载量。旧的 450 KB 静态库预算可由 `node tools/measure.mjs --check` 单独检查。
