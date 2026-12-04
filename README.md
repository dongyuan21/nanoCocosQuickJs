# nanoCocosQuickJs

一个用于开发、导出和运行 2D 小游戏的 Cocos / QuickJS 原生引擎原型。游戏项目提供逻辑、画布尺寸和可选 PNG 精灵，导出器生成一个 `.cqj` 包。同一个播放器负责执行字节码、更新游戏、投递触摸事件和绘图。引擎源码没有游戏名、棋盘规则或示例关卡。

[长期开发任务与验收指标](https://github.com/dongyuan21/nanoCocosQuickJs/issues/1)

| 可运行的导出物 | 操作 | 覆盖的引擎能力 |
| --- | --- | --- |
| [Signal Garden](examples/exports/signal.cqj) · [项目](examples/signal) | 看完闪烁顺序再依次点按 | Cocos 原生矩形实例、触摸命中、状态切换 |
| [Ferry Light](examples/exports/paddle.cqj) · [项目](examples/paddle) | 按住并左右拖动挡板接住光点 | 按时间更新、连续输入、原生父子节点、Creator 预制体、透明 PNG |
| [Layers](examples/exports/layers.cqj) · [场景与源码](examples/layers) | 点按或拖动，移动两枚重叠精灵 | Creator 场景导入、锚点、遮挡顺序、节点绑定 |
| [Twins](examples/exports/instances.cqj) · [场景与预制体](examples/instances) | 松手显示第二枚标记，从各自所在半区拖动 | 在场景中放置同一预制体两次、实例覆盖和资源共享 |

## 构建与导出

宿主开发环境需要 CMake 3.20+、C/C++17 编译器、Node.js 18+/npm、Python 3 和 `patch`。宿主实测环境为 Linux x86-64。CMake 默认获取 Cocos 3.8.8 所需的 Boost 1.78 头文件。已有本地副本时，可传入 `-DCQJ_BOOST_INCLUDE=/path/to/boost_1_78_0`。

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

导出器分别编译启用和关闭 Terser 压缩改写的脚本，两种方式都缩短局部名称。候选包包含完整资源与包头，仅当原始字节数和 ZIP Deflate（级别 9）字节数均未增加、且至少一项减少时替换默认结果。额外编译发生在导出阶段，播放器继续使用原有包格式。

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

`dt` 以秒计，单次更新上限为 0.1 秒。坐标原点为左上角。主指按下、拖动时 `down=true`，释放和取消时为 false。`new stage.Rect(x,y,w,h)` 创建 Cocos 原生矩形，支持 `contains(px,py)` 与可读写属性 `x`。引擎在脚本启动和每次回调后执行 Promise 待处理任务。`scene.json` 是导出清单。

### 原生节点与 Creator 预制体

游戏可以在初始化时创建节点，每帧只更新变化的属性。下面的光点位于画布坐标 `(35, 18)`。移动或隐藏 `group` 会同时影响它的子节点。

```js
const group = stage.root.child().setPosition(30, 10);
const light = group.child().setPosition(5, 8).setSprite('beacon');
globalThis.scene = {
    frame() {},
    pointer(x, y, down) { if (down) group.setPosition(x, y); }
};
```

`child()` 返回新节点。`setPosition(x,y)` 设置本地位置，`setRect(w,h,rgb)` 和 `setSprite(name)` 设置节点的绘制内容。父节点先绘制，同一父节点下按子节点顺序绘制，`setSiblingIndex(i)` 可调整该顺序。`setVisible(false)` 隐藏整棵子树，`setParent(null)` 可摘下节点并保留脚本引用，重新挂载时保留本地位置。树深上限为 128 层，包含根节点。使用场景图后每帧清屏，执行 `frame` 回调与微任务，再绘制节点。

[挡板示例的清单](examples/paddle/scene.json) 用 `prefabs` 声明 Creator 3.8 的 `.prefab` 文件，用 `spriteFrames` 把帧 UUID 映射到已声明的独立 PNG。脚本调用 `stage.prefabs.beacon(parent)` 即可实例化。导出器将静态节点层级、位置、激活状态、UI 锚点和原尺寸普通 Sprite 转为字节码；原始预制体 JSON 不进入游戏包。当前仅支持平移，旋转、缩放、切片精灵、自定义活动组件与嵌套预制体等输入会导致导出失败。

### 从 Creator 3.8 导出静态 2D 场景

在 [示例清单](examples/layers/scene.json) 中，`scene` 指向 `assets/Layers.scene`。导出器遍历场景和清单中列出的预制体，按 SpriteFrame UUID 在项目的 `assets/` 目录及其子目录中查找 `.png.meta`，将实际引用的整张 PNG 打入包。同一文件供多个节点、场景和预制体使用时可以共享。移动图片时一并移动它的 `.meta` 即可保留引用。

脚本动态调用 `setSprite(name)` 的图片仍通过 `sprites` 显式声明；已有 `spriteFrames` 映射优先。自动解析支持未裁剪、未旋转的独立 PNG。导出器在构建时读取场景，在执行首个游戏脚本前创建原生节点。纯展示场景可以省略 `scripts`。`sceneNodes` 按需把 Creator 节点的序列化 `_id` 绑定为脚本别名，例如 `stage.nodes.pair`。未绑定的节点照常绘制。

支持 Creator 默认 2D 模板中的单个居中 Canvas、与清单逻辑分辨率一致的设计尺寸、默认边缘对齐 Widget 和全视口黑底正交相机。Canvas 中的普通节点支持平移、显隐和原尺寸 Sprite。子节点按 Creator 顺序绘制，中心锚点和向上的 Y 轴在导出时转换为播放器坐标。游戏脚本调用 `setPosition` 时使用播放器的父节点局部坐标，Y 向下。旋转、缩放、自定义活动组件、动态布局和嵌套预制体等超出首版范围的配置会产生导出错误。

```sh
node tools/export.mjs examples/layers build/games/layers.cqj
build/host/native/player/cqj-preview build/games/layers.cqj build/layers.ppm <<'EVENTS'
pointer 40 32 1
frame 0
EVENTS
```

### 在场景里放置预制体

[Twins](examples/instances) 的 Canvas 下放有两个 Marker 实例。导出器从 `cc.PrefabInfo.asset` 读取 UUID，在 `assets/` 下匹配 `.prefab.meta`，再加载对应的 `.prefab`。场景实例可以直接引用预制体文件，无需将它列入脚本使用的 `prefabs` 清单。同一场景内同一资产的节点创建代码只生成一次，播放器为每次放置创建独立节点。SpriteFrame 继续通过已有的资源收集流程共享。

当前支持实例根节点的本地二维位置、显隐覆盖和名称记录，按 Creator 的覆盖列表顺序应用，缺省值来自预制体。使用清单中的 `sceneNodes` 绑定各实例的根节点 ID，脚本可独立移动或显示它们。子节点和组件属性覆盖、挂载或移除组件、预制体内部再嵌套预制体仍待支持；遇到这些配置会在导出阶段报错。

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

在 API 25 arm64 模拟器的命令行播放器中回放了两个导出包。使用预制体的挡板游戏接收拖动并推进一帧，使用直接绘制接口的记忆游戏经过倒计时和一次正确点按。两次输出的 PPM 均与相同输入下的 Linux 宿主结果逐字节一致。

安装上面的挡板 APK 后，在已解锁、使用默认显示颜色的设备上可重跑窗口输入检查。测试从 NativeActivity 截屏中定位挡板，向左拖动一个挡板宽度，并检查后续截屏中的新位置。

```sh
adb install -r build/games/paddle.apk
python tests/android-paddle.py
```

## 当前实现与验证范围

- **Cocos 后端**。复用锁定提交的 `se::Value`、`se::State`、`RefCounter`、`HandleObject` 和 `cc::Rect`。QuickJS 后端管理上下文、转换函数参数与返回值，实现了一个原生类的构造、属性、类型检查和 GC 终结回调。原生场景图直接使用同一提交的 `cc::Node` 管理节点归属、兄弟顺序和世界坐标。本播放器在构建目录中裁掉 Node 的私有 JS 共享视图与 3D Scene 检查，并选择 Vec3 标量实现。完整 SWIG 自动绑定仍待实现。
- **游戏资源**。无图片时使用 CQJ1，将逻辑分辨率与字节码一起导出。含 PNG 时使用 CQJ2，离线解码 RGBA 并按图片选择原始像素或游程编码。播放器校验尺寸和段长，加载时解码一次，绘制时支持裁剪和透明混合。
- **验证**。宿主测试从真实游戏包检查像素、动画、触摸、状态变化与微任务，并创建 100,000 个原生矩形验证构造、属性访问和释放路径。节点测试覆盖重新挂载、子树显隐、层次调整和旧位置重绘；预制体测试读取锁定版本的 Creator 默认 Sprite 模板并检查锚点与导入失败路径。另有源码执行与原生函数注册测试。Android 构建关闭源码解析器，仅打包 arm64 原生库和游戏资源。
- **开发边界**。当前渲染器是软件像素画布。音频、完整 JNI 业务桥、真机性能和大规模项目覆盖尚未验收。

早期 `tools/measure.mjs` 和 `benchmarks/tiles` 保留作脚本编码实验。其可玩 H5 使用另一套示例规则。与原生导出游戏比较整包体积时，应另建玩法、素材和交互一致的基线，并分别记录冷安装和引擎复用后的下载量。旧的 450 KB 静态库预算可由 `node tools/measure.mjs --check` 单独检查。

## 性能基准

优先优化等效玩法的运行性能，允许为减少 CPU 工作增加字节码。首个纯 H5 对照为 [Signal Garden](benchmarks/signal/index.html)。它直接加载同一个游戏项目的 JavaScript，并在浏览器里生成与原生引擎相同的 128×160 RGBA 像素。正常打开页面可游玩，基准模式用于固定输入回放。

```sh
cmake --build build/host --target cqj-frame-bench cqj-window-test
python benchmarks/signal/compare.py --chrome /path/to/chrome
build/host/native/player/cqj-window-test --bench
```

两端以 1/60 秒更新游戏时间，每 53 帧在同一位置按下和释放。预热 240 帧后，采集 41 批、每批 80 帧。计时包含脚本逻辑、输入处理和 CPU 绘图，批末在计时区外校验像素。脚本交替启动两个程序，各测七轮，输出逐轮结果及中位数。P50/P95 描述每批平均每帧耗时的分布。H5 使用内存像素缓冲，游玩时由 Canvas 显示。窗口提交、屏幕合成和真实触摸延迟需要另外测量。

在 Linux x86-64、AMD EPYC 9V74、Release 构建与 Chrome Headless Shell 158.0.8127.107 上，本次原生 P50/P95 为 **13.70 / 15.03 µs**，H5 为 **21.25 / 22.50 µs**，两侧校验值均为 `2865709873`。[逐轮数据](benchmarks/signal/results.csv)

窗口缩放基准独立比较旧的逐像素除法与新的列索引和扫描行复用。在宿主内存中绘制不同宽高、步长及黑边，每次先校验两种算法的全部输出，再汇总计时。Android 真机的屏幕显示与掉帧情况仍待实测。
