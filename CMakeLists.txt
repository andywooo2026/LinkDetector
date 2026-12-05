cmake_minimum_required(VERSION 3.16)
project(LinkExtractor LANGUAGES CXX)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 自动探测系统里的 Qt6 或 Qt5
find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets Network)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets Network)

# Qt6 下 QTextCodec 被拆分到 Core5Compat 模块里（用于识别 GBK 等非 UTF-8 编码的网页）
if(QT_VERSION_MAJOR EQUAL 6)
    find_package(Qt6 REQUIRED COMPONENTS Core5Compat)
endif()

add_executable(LinkExtractor WIN32
    main.cpp
    mainwindow.h
    mainwindow.cpp
    app.rc
)

# 源码是 UTF-8（无 BOM）编码，MSVC 默认按系统代码页（中文系统是 GBK）读取源文件，
# 会把中文字符串字面量解析乱掉。加 /utf-8 强制 MSVC 按 UTF-8 读源码 + 生成执行期字符集。
if (MSVC)
    target_compile_options(LinkExtractor PRIVATE /utf-8)
endif()

# 编译完成后自动运行 windeployqt，把程序依赖的 Qt DLL 拷贝到 exe 同目录，
# 这样直接双击 exe 也能跑，不用手动拷 DLL 或者改 PATH。
if (WIN32)
    find_program(WINDEPLOYQT_EXECUTABLE windeployqt
        HINTS "${CMAKE_PREFIX_PATH}/bin" "${CMAKE_PREFIX_PATH}"
    )
    if (WINDEPLOYQT_EXECUTABLE)
        add_custom_command(TARGET LinkExtractor POST_BUILD
            COMMAND "${WINDEPLOYQT_EXECUTABLE}"
                    --no-translations
                    --no-system-d3d-compiler
                    "$<TARGET_FILE:LinkExtractor>"
            COMMENT "运行 windeployqt 拷贝 Qt 运行时依赖到输出目录"
        )
    else()
        message(WARNING "找不到 windeployqt，编译后需要手动拷贝 Qt DLL 到 exe 目录，"
                         "或检查 CMAKE_PREFIX_PATH 是否指向正确的 Qt 安装路径")
    endif()
endif()

target_link_libraries(LinkExtractor PRIVATE
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::Network
)

if(QT_VERSION_MAJOR EQUAL 6)
    target_link_libraries(LinkExtractor PRIVATE Qt6::Core5Compat)
endif()
