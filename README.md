# 网页链接提取工具（LinkExtractor）

用 C++ / Qt Widgets 写的小工具：输入一个网页地址，抓取该页面 HTML，把页面里所有的
`<a>` 链接按「内部链接（与网页同域名）」和「外部链接（跨域名）」分成两个表格列出来，
每一行同时显示**锚文本**和**完整链接地址**。

已经在本机（Ubuntu 24.04 + Qt 5.15）编译并跑通，代码同时兼容 Qt5 / Qt6。

## 功能

- 输入网址（可以不写 `https://`，会自动补全），点击"获取链接"即可抓取
- 自动跟随 HTTP 重定向
- 自动识别页面编码（优先读 HTTP 响应头里的 charset，其次读 `<meta charset=...>`，
  支持 UTF-8 / GBK / GB2312 等常见中文网页编码）
- 正确处理相对链接（`/a/b.html`、`../c.html` 等）以及 `<base href="...">`
- 自动解码 HTML 实体（`&amp;` `&#20013;` 等），锚文本会去除内部嵌套标签，只保留纯文本
- 自动跳过 `javascript:`、`mailto:`、`tel:`、纯锚点 `#xxx` 这类非页面链接
- 表格支持点击表头排序，鼠标悬停可看完整文本（避免过长内容被截断看不全）
- 一键导出结果到 `.txt` 文件（内部/外部分区，制表符分隔"锚文本\t链接地址"）

## 判断"内部/外部"的规则

比较链接域名与当前网页域名（自动忽略 `www.` 前缀），相同则算内部链接，不同则算外部链接。
这是一个简化规则（没有做完整的公共后缀/主域名比对），对绝大多数网站够用；
如果你的网站结构比较特殊（例如多个子域名都算"自己人"），可以在 `isSameSite()` 函数里调整逻辑。

## 局限性

- 只抓取服务器返回的原始 HTML，**不会执行 JavaScript**，所以纯前端渲染（SPA）生成的链接抓不到
- 用正则表达式解析 HTML（没有引入完整的 HTML 解析库），对绝大多数网页够用，
  但格式非常不规范的 HTML（比如属性没加引号又跨了好几行）可能会漏掉个别链接
- 只统计 `http://` / `https://` 协议的链接

## 编译方法

需要：CMake ≥ 3.16，Qt5（qtbase5-dev）或 Qt6（含 Widgets、Network 模块；
Qt6 还需要额外的 **Core5Compat** 模块，因为 GBK 等编码识别用到了 `QTextCodec`）。

### Ubuntu / Debian

```bash
# Qt5 方案（最省事）
sudo apt install qtbase5-dev cmake g++

# 或者 Qt6 方案
sudo apt install qt6-base-dev qt6-5compat-dev cmake g++
```

```bash
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
make -j$(nproc)
./LinkExtractor
```

### Windows / macOS

用 Qt 官方在线安装器装好 Qt5 或 Qt6（Qt6 记得勾选 **Qt 5 Compatibility Module**），
然后用 Qt Creator 直接打开 `CMakeLists.txt` 作为项目，点击运行即可；
或者用命令行 `cmake` + 对应编译器（MSVC / MinGW / clang）编译，方法同上。

### 用 Visual Studio 2026

**不要**用 Qt VS Tools 里的"Qt Widgets Application"模板新建工程（那个模板自带一个
`.ui` 设计器窗体，会和本项目纯代码搭界面的写法冲突）。正确做法：

1.（可选）`扩展 → 管理扩展 → 联机` 装 **Qt Visual Studio Tools** 插件
2. `扩展 → Qt VS Tools → Qt Options` 把 Qt 安装路径加进去，选 **msvc** 编译套件版本
   （不要选 mingw 版本，要和 VS 的编译器匹配）
3. `文件 → 打开 → 文件夹`，直接选中本项目所在文件夹（不用新建工程，VS 会
   自动识别 `CMakeLists.txt` 和 `CMakePresets.json`）
4. 打开 `CMakePresets.json`，把里面的 `CMAKE_PREFIX_PATH` 改成你自己 Qt 的实际安装路径
5. VS 顶部配置下拉框选 `windows-x64-debug`，`生成 → 全部生成`
6. 如果 F5 运行时报缺少 `Qt6Core.dll` 等：调试环境变量 `PATH` 里加上 Qt 的 `bin` 目录
   （如 `C:\Qt\6.7.3\msvc2019_64\bin`）；打包给别人用时对 exe 运行一次
   `windeployqt.exe` 自动拷贝所需 DLL

## 文件说明

- `CMakeLists.txt` — 构建脚本
- `main.cpp` — 程序入口
- `mainwindow.h` / `mainwindow.cpp` — 主窗口：界面、网络请求、HTML解析、导出逻辑
