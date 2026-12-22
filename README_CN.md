# gzcfgio

[English](README.md)

## 简介

gzcfgio 是一个用 C++14 编写的 Lua 配置读写库。受 [nlohmann/json](https://github.com/nlohmann/json) 启发，gzcfgio 允许你用一行宏列出结构体成员，自动生成 Lua 表与 C++ 对象之间的读写函数。只需要访问某个字段时，可以直接按路径读取。也可以跳过结构体定义，直接导出 Lua 表。

## 当前状态

CMake 包的默认版本为 `0.1.0`。现有测试覆盖配置加载、类型转换、容器顺序、结构体映射和序列化。在 Linux、GCC 13 和 CMake 3.28 环境下，已分别使用 Lua 5.3.0 和 Lua 5.4.6 验证下文的构建步骤和示例。

## 构建与安装

需要支持 C++14 的编译器、CMake 3.14 或更高版本，以及 **Lua 5.3 或更高版本**的开发包（含 `lua.hpp`）。推荐使用 Lua 5.4。在仓库根目录执行以下命令，构建动态库、运行测试并安装到本地目录。

```sh
cmake -S . -B build -DCMAKE_CXX_STANDARD=14 -DCMAKE_INSTALL_PREFIX="$PWD/install"
cmake --build build
(cd build && ctest --output-on-failure)
cmake --build build --target install
```

CMake 通过 `pkg-config` 依次查找 `lua5.4`、`lua5.3` 和 `lua`，最低版本均为 5.3。使用自定义安装路径时，可在配置阶段指定 `-DLUA_INCLUDE_DIR=...`、`-DLUA_LIBRARY_DIR=...` 和 `-DLUA_LIBRARY=...`。构建 gzcfgio 和应用程序时，请使用同一版本的 Lua 头文件和库。

如需构建静态库，设置 `-DBUILD_SHARED_LIBS=OFF -DBUILD_STATIC_LIBS=ON`。如需跳过测试构建，设置 `-Dgzcfgio_build_test=OFF`。

## 简单示例

在仓库根目录创建 `demo/` 目录，放入以下三个文件。

**`demo/config.lua`**

```lua
local base_port = 8000
server = {
    host = "localhost",
    port = base_port + 80,
    enabled = true,
    routes = {"/health", "/status"}
}
```

**`demo/main.cpp`**

```cpp
#include <iostream>
#include <string>
#include <vector>
#include <lua_cfg_macros.h>

struct Server {
    std::string host;
    int port;
    bool enabled;
    std::vector<std::string> routes;
};

GZCFGIOLUA_DEFINE_BRIDGE(Server, host, port, enabled, routes)

int main() {
    using namespace gz_cfgio;
    std::string error;
    auto cfg = LuaCfgIo::LoadFile("config.lua", &error);
    if (!cfg.Good()) {
        std::cerr << error << '\n';
        return 1;
    }

    Server server{};
    auto rc = cfg.At("server").GetTo(server);
    if (rc != RetCode::OK) {
        std::cerr << "server: " << rc_to_str(rc) << '\n';
        return 1;
    }

    std::string route;
    rc = cfg.AtPath("/server.routes[1]").GetTo(route);
    if (rc != RetCode::OK) {
        std::cerr << "server.routes[1]: " << rc_to_str(rc) << '\n';
        return 1;
    }

    std::cout << "-- " << server.host << ':' << server.port << route << '\n';
    std::cout << serialize_to_lua(server, "server") << '\n';
}
```

**`demo/CMakeLists.txt`**

```cmake
cmake_minimum_required(VERSION 3.14)
project(demo LANGUAGES CXX)
find_package(gzcfgio CONFIG REQUIRED)
add_executable(demo main.cpp)
target_compile_features(demo PRIVATE cxx_std_14)
target_link_libraries(demo PRIVATE gzcfgio::gzcfgio)
```

在仓库根目录执行以下命令。程序从运行时的工作目录查找 `config.lua`。

```sh
cmake -S demo -B demo/build -DCMAKE_PREFIX_PATH="$PWD/install" -DCMAKE_CXX_STANDARD=14
cmake --build demo/build
(cd demo && ./build/demo)
```

程序第一行输出 `-- localhost:8080/health`，随后输出给 `server` 赋值的 Lua 代码，其中端口已计算为 `8080`。第一行是 Lua 注释，因此可以把完整输出重定向到新的配置文件。

## 使用方法

### 加载配置与读取字段

`LuaCfgIo::LoadFile(path, &error)` 和 `LuaCfgIo::LoadBuffer(data, size, &error)` 执行脚本后，通过根节点提供对全局变量的访问。请在脚本顶层使用 `server = {...}` 赋值。局部变量和仅通过 `return` 返回的表不会出现在根节点中。读取前请先检查 `Good()`。

| 操作 | 示例 |
| --- | --- |
| 读取字段到已有变量 | `cfg.At("server").At("port").GetTo(port)` |
| 从全局根节点按绝对路径读取 | `cfg.AtPath("/server.routes[1]").GetTo(route)` |
| 从当前节点按相对路径读取 | `cfg.At("server").AtPath("routes[1]").GetTo(route)` |
| 访问名称中含点号的键 | `cfg.AtPath("/server['log.level']")` |
| 加载内存中的字符串 | `LuaCfgIo::LoadBuffer(text.data(), text.size(), &error)` |

`GetTo(value)` 返回 `RetCode`。用 `RetCode::OK` 判断是否成功，用 `rc_to_str(rc)` 获取错误描述。常见错误包括字段缺失（`NotFound`）、类型不匹配（`TypeError`）、数值越界（`OutOfRange`）和路径语法错误（`ParamError`）。读取复合对象失败时，部分字段可能已经更新。若需保留旧配置，请先读入临时对象，成功后再替换。

`Good()` 和 `ErrorCode()` 只反映节点加载或查找是否成功。用 `LastConversionCode()` 查询当前节点句柄最近一次 `Get<T>()`、`GetTo()` 或隐式转换的结果。初始值为 `RetCode::OK`，重试成功后恢复为 `OK`。转换失败后，仍可继续读取该节点、访问子节点或导出原值。

### 类型映射与导出

- 在结构体所在的命名空间中使用 `GZCFGIOLUA_DEFINE_BRIDGE`，同时生成读取和输出函数。如需访问私有成员，在类内使用 `GZCFGIOLUA_DEFINE_BRIDGE_INTRUSIVE`。
- `serialize_to_lua(server, "server")` 将 C++ 对象输出为带变量名的 Lua 赋值语句。`cfg.At("server").OutputLuaValue(os)` 只输出 Lua 节点求值后的内容，不保留原始注释、表达式和字段顺序。
- `std::vector` 等动态顺序容器按已有正整数键的升序读取，跳过空洞和其他键。按位置读取 `std::pair` 和 `std::tuple` 时，所需索引必须从 1 开始连续存在。`std::pair` 也支持 `first` 和 `second` 字段。

更多示例见[配置读取测试](tests/test_luacfgio.cpp)和[序列化测试](tests/test_lua_serializer.cpp)。

## 使用约束

### 在 C++ 中修改 Lua 配置

`LuaCfgIo` 目前只提供对已加载配置值的只读访问。例如，调用 `GetTo(server)` 后修改 C++ 对象的 `server.port`，不会更新 Lua 表，也不会改写原始 Lua 配置脚本。如需保存修改后的配置，可用 `serialize_to_lua(server, "server")` 将新的 Lua 赋值语句写入文件。新生成的代码不会保留原脚本中的注释和表达式。

### multimap 中重复键的顺序

将 Lua 键值对数组读入 `std::multimap` 或 `std::unordered_multimap` 时，gzcfgio 使用 `lua_next()` 遍历，**不保证同一键下的值按原数组索引顺序排列**。例如，读取 `{{"a", 1}, {"a", 2}}` 后，键 `"a"` 的两个值都会保留，但 `equal_range("a")` 可能先返回 `1`，也可能先返回 `2`。如果需要保留原数组的索引顺序，可将该示例读入 `std::vector<std::pair<std::string, int>>`。

### Lua 脚本执行与元方法

请只加载可信脚本。加载器会执行 Lua 代码，默认打开基础库、包管理库和字符串库。可通过可选的 `extra_init` 回调在脚本执行前注册其他库或函数。

`At()` 和 `AtPath()` 查找缺失的全局变量或表字段时，可能触发 `__index`。读取 C 数组或 `std::array` 时，获取表长度可能触发 `__len`。这些读取操作没有 `lua_pcall()` 保护。即使配置已成功加载，元方法抛出的错误仍可能触发 Lua PANIC，导致进程在返回 `RetCode` 之前终止。

建议将所需字段直接存入配置表。使用元方法时，请让 `__index` 对未知键返回 `nil` 或默认值，让 `__len` 返回有效的非负整数，避免在读取过程中抛出错误。

### 键与数值转换

- `At()` 接受字符串键和整数键，浮点参数会导致编译失败。路径中的数值键必须精确表示 `int64_t` 范围内的整数。例如 `[1.53e3]` 访问键 `1530`，而 `[1.5]` 是无效路径。
- 默认只接受 Lua 整数作为整数输入。设置 `GZCFGIO_STRICT_INTEGER=0` 后，还允许 `lua_tointegerx` 能够转换的值，例如 `1.0` 和 `"42"`。带小数部分的 `1.5` 仍会读取失败。读取布尔值时，除了 Lua 布尔值，还按上述整数规则接受 `0` 和 `1`。
- 浮点数读取允许下溢。保留 NaN 和正负无穷需要 IEEE 754 支持。有限数超出目标类型范围时返回 `OutOfRange`。

### 数值输出精度与格式

`OutputLuaValue()` 和 `serialize_to_lua()` 使用调用方提供的输出流设置。默认精度可能把 `1.234567891234` 写成 `1.23457`。如果 `1.0` 被写成 `1`，Lua 重新加载后会将其识别为整数。如果仅设置 `std::hex`，十进制的 `16` 会被写成 `10`，Lua 会将其读成十进制的 10。

如果输出需要重新加载，建议使用十进制整数、以点为小数分隔符，并保留足够的有效数字。以下代码使用示例中已加载的 `cfg` 导出求值后的配置表。

```cpp
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>

std::ostringstream os;
os.imbue(std::locale::classic());
os << std::dec << std::defaultfloat << std::showpoint
   << std::setprecision(std::numeric_limits<lua_Number>::max_digits10);
os << "server = ";
cfg.At("server").OutputLuaValue(os);
```

`std::showpoint` 可以保留整数值的浮点形式。使用 `serialize_to_lua()` 时，应按待输出的 C++ 浮点类型选择 `max_digits10`。提高输出精度无法让超出 `lua_Integer` 范围的整数以 Lua 整数形式读回。

### 宽字符串的二进制表示

gzcfgio 按本机原始字节存储 `std::wstring`、`std::u16string` 和 `std::u32string` 类型的值及 map 键，保留内嵌的空字符，不进行编码转换。读写双方的字符宽度、字节序和字符表示必须一致。跨平台传递文本时，建议使用 `std::string` 并约定 UTF-8 等编码。

如果 Lua 字符串的字节数不是 `sizeof(CharT)` 的整数倍，读取字符串、map 键或字符数组时会返回 `RetCode::TypeError`。C 风格字符串在输出时遇到第一个空字符就会停止。如需保留内嵌的空字符，请使用 `std::basic_string`。

## 已知问题

### 普通 map 遇到重复键时保留的值不确定

将键值对数组读入 `std::map` 或 `std::unordered_map` 时，每个键只保留遍历时遇到的第一个值。由于 Lua 的 `lua_next()` 不保证按索引顺序遍历，读取 `{{"x", 11}, {"x", 22}}` 后，键 `"x"` 对应的值可能是 `11`，也可能是 `22`，且不会报错。

建议确保键唯一，或先按索引顺序将键值对读入 `std::vector<std::pair<std::string, int>>`，再自行处理重复键。

## 第三方依赖

| 依赖 | 许可证 | 用途 |
| --- | --- | --- |
| [Lua](https://www.lua.org/) 5.3 或更高版本 | [MIT](https://www.lua.org/license.html) | 外部依赖，用于执行配置脚本和访问 Lua 值 |
| [doctest 2.4.12](https://github.com/doctest/doctest/tree/v2.4.12) | [MIT](thirdparty/doctest/LICENSE.txt) | 随源码提供，仅用于单元测试 |

Lua 5.3.0 © 1994–2015 Lua.org, PUC-Rio。Lua 5.4.6 © 1994–2023 Lua.org, PUC-Rio。如果随产品分发 Lua，请附上实际分发版本的版权声明和许可证。

doctest © 2016–2023 Viktor Kirilov。[doctest 头文件](thirdparty/doctest/doctest.h)注明，部分代码来自 Catch2 和 lest，采用 [Boost Software License 1.0](thirdparty/doctest/LICENSE_1_0.txt)。

## 许可证

gzcfgio 采用 [MIT 许可证](LICENSE)。
