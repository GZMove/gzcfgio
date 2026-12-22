# gzcfgio

[简体中文](README_CN.md)

## Introduction

gzcfgio is a C++14 library for reading and writing Lua configuration files. Inspired by [nlohmann/json](https://github.com/nlohmann/json), it lets you map Lua tables to C++ structs by listing their fields once. You can also read a single value by path or export a Lua table without defining a C++ type.

## Project status

The default CMake package version is `0.1.0`. The current test suite covers loading, type conversions, container ordering, struct mapping, and serialization. The build and example below have been verified on Linux with GCC 13 and CMake 3.28, using both Lua 5.3.0 and Lua 5.4.6.

## Build and install

Use a C++14 compiler, CMake 3.14 or later, and development files for **Lua 5.3 or later**, including `lua.hpp`. Lua 5.4 is the recommended version. Run these commands from the repository root to build the shared library, run the tests, and install locally.

```sh
cmake -S . -B build -DCMAKE_CXX_STANDARD=14 -DCMAKE_INSTALL_PREFIX="$PWD/install"
cmake --build build
(cd build && ctest --output-on-failure)
cmake --build build --target install
```

CMake searches `pkg-config` for `lua5.4`, `lua5.3`, then `lua` (version 5.3 or later). For a custom installation, pass `-DLUA_INCLUDE_DIR=...`, `-DLUA_LIBRARY_DIR=...`, and `-DLUA_LIBRARY=...` when configuring. Use matching Lua headers and libraries for gzcfgio and your application.

To build a static library, set `-DBUILD_SHARED_LIBS=OFF -DBUILD_STATIC_LIBS=ON`. To skip building tests, set `-Dgzcfgio_build_test=OFF`.

## Quick start

Create a `demo/` directory with the following three files.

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

From the repository root, build and run the example. The program looks for `config.lua` in its working directory.

```sh
cmake -S demo -B demo/build -DCMAKE_PREFIX_PATH="$PWD/install" -DCMAKE_CXX_STANDARD=14
cmake --build demo/build
(cd demo && ./build/demo)
```

The first line is `-- localhost:8080/health`. The remaining output is a Lua assignment for `server` with the computed port `8080`. The first line is a Lua comment, so you can redirect the entire output to a new configuration file.

## Usage

### Load and read values

`LuaCfgIo::LoadFile(path, &error)` and `LuaCfgIo::LoadBuffer(data, size, &error)` execute the script and expose its globals. Assign `server = {...}` at the top level. A local variable or a table returned by the script alone will not appear at the root. Check `Good()` before reading.

| Operation | Example |
| --- | --- |
| Read a field into an existing variable | `cfg.At("server").At("port").GetTo(port)` |
| Read a path from the global root | `cfg.AtPath("/server.routes[1]").GetTo(route)` |
| Read a relative path from a node | `cfg.At("server").AtPath("routes[1]").GetTo(route)` |
| Read a key containing a dot | `cfg.AtPath("/server['log.level']")` |
| Load a string in memory | `LuaCfgIo::LoadBuffer(text.data(), text.size(), &error)` |

`GetTo(value)` returns a `RetCode`. Check for `RetCode::OK` and use `rc_to_str(rc)` for diagnostics. Common errors include `NotFound` for missing fields, `TypeError` for incompatible types, `OutOfRange` for numeric overflow, and `ParamError` for malformed paths. A failed composite read may update some fields. Read into a temporary object if you need to keep the previous configuration on failure.

`Good()` and `ErrorCode()` report whether loading or looking up the node succeeded. Use `LastConversionCode()` to check the most recent `Get<T>()`, `GetTo()`, or implicit conversion on that handle. It starts at `RetCode::OK` and returns to `OK` after a successful retry. A conversion failure leaves the node available for further reads, child lookups, and export.

### Map and export data

- Define `GZCFGIOLUA_DEFINE_BRIDGE` next to the struct in its namespace. It generates both reading and writing functions. For private members, use `GZCFGIOLUA_DEFINE_BRIDGE_INTRUSIVE` inside the class.
- Use `serialize_to_lua(server, "server")` to write a C++ object as a named Lua assignment. Use `cfg.At("server").OutputLuaValue(os)` to write the evaluated Lua value alone. The latter does not preserve comments, expressions, or field order.
- Dynamic sequences such as `std::vector` read existing positive integer keys in ascending order, skipping holes and other keys. Positional `std::pair` and `std::tuple` require consecutive positions starting at 1. A pair can also use `first` and `second`.

See [configuration tests](tests/test_luacfgio.cpp) and [serialization tests](tests/test_lua_serializer.cpp) for more examples.

## Usage constraints

### Editing Lua configurations from C++

The `LuaCfgIo` API currently provides read-only access to loaded configuration values. For example, changing `server.port` in the C++ object after `GetTo(server)` leaves both the Lua table and the original script unchanged. To save the updated configuration, use `serialize_to_lua(server, "server")` to write a new Lua assignment to a file. This creates fresh Lua source and does not preserve the original comments or expressions.

### Duplicate keys in multimaps

When reading a Lua array of key-value pairs into `std::multimap` or `std::unordered_multimap`, gzcfgio uses `lua_next()`, which can visit entries out of index order. For example, `{{"a", 1}, {"a", 2}}` preserves both values for `"a"`, but `equal_range("a")` may yield them in either order. If order matters, read the array into `std::vector<std::pair<std::string, int>>` to preserve the Lua index order.

### Lua execution and metamethods

Load only trusted scripts. The loader executes Lua code and opens the base, package, and string libraries. Use the optional `extra_init` callback to register additional libraries or functions before execution.

Looking up a missing global or table field with `At()` or `AtPath()` can invoke `__index`. Reading a C array or `std::array` can invoke `__len`. These reads run outside `lua_pcall()`. Even after a successful load, an error in a metamethod can trigger a Lua panic and terminate the process before the caller receives a `RetCode`.

Store fields directly when possible. If you use metamethods, have `__index` return `nil` or a default for unknown keys and `__len` return a nonnegative integer. Avoid raising errors during reads.

### Keys and numeric conversions

- Use string or integer keys with `At()`. Floating-point arguments are rejected at compile time. Numeric paths must evaluate to exact integers in the `int64_t` range. For example, `[1.53e3]` selects key `1530`, while `[1.5]` is invalid.
- Integer reads require Lua integers by default. Setting `GZCFGIO_STRICT_INTEGER=0` also accepts values that `lua_tointegerx` can convert, including `1.0` and `"42"`. Fractional values such as `1.5` still fail. Boolean reads accept Lua booleans and follow the integer rules for `0` and `1`.
- Floating-point reads allow underflow. Preserving NaN and signed infinities requires IEEE 754 support. A finite value outside the target type's range returns `OutOfRange`.

### Output precision and formatting

`OutputLuaValue()` and `serialize_to_lua()` use the caller's stream settings. Default precision can round `1.234567891234` to `1.23457`. Writing `1.0` as `1` changes its Lua type to integer on reload. With `std::hex` alone, decimal `16` is written as `10`, which Lua reads as decimal ten.

For output you plan to reload, use a decimal point, decimal integers, and enough significant digits. With the loaded `cfg` from the example, you can write the evaluated table as follows.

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

`std::showpoint` keeps whole-valued floats in floating-point form. For `serialize_to_lua()`, select `max_digits10` for the C++ floating-point type being written. Increasing precision cannot make an integer outside the `lua_Integer` range round-trip as a Lua integer.

### Wide strings as binary data

gzcfgio stores `std::wstring`, `std::u16string`, and `std::u32string` values and map keys as native bytes, including embedded nulls. It performs no text conversion. Readers and writers must agree on the character width, byte order, and representation. For portable text, use `std::string` with an agreed encoding such as UTF-8.

If the Lua string length in bytes is not a multiple of `sizeof(CharT)`, reading a string, map key, or character array returns `RetCode::TypeError`. C-style strings stop at the first null character on output. Use `std::basic_string` to preserve embedded nulls.

## Known issues

### Duplicate keys in maps can select different values

When reading an array of key-value pairs into `std::map` or `std::unordered_map`, only the first value encountered for each key is retained. Lua's `lua_next()` does not guarantee index order, so `{{"x", 11}, {"x", 22}}` may yield either `11` or `22` for `"x"` without reporting an error.

Use unique keys or read the pairs into `std::vector<std::pair<std::string, int>>` in index order and handle duplicates explicitly.

## Third-party dependencies

| Dependency | License | Use |
| --- | --- | --- |
| [Lua](https://www.lua.org/) 5.3 or later | [MIT](https://www.lua.org/license.html) | External library for executing configuration scripts and accessing Lua values |
| [doctest 2.4.12](https://github.com/doctest/doctest/tree/v2.4.12) | [MIT](thirdparty/doctest/LICENSE.txt) | Bundled with the source tree for unit tests only |

Lua 5.3.0 © 1994–2015 Lua.org, PUC-Rio. Lua 5.4.6 © 1994–2023 Lua.org, PUC-Rio. If you redistribute Lua, include the copyright notice and license from the version you ship.

doctest © 2016–2023 Viktor Kirilov. The [doctest header](thirdparty/doctest/doctest.h) credits Catch2 and lest for portions of the code covered by the [Boost Software License 1.0](thirdparty/doctest/LICENSE_1_0.txt).

## License

gzcfgio is licensed under the [MIT License](LICENSE).
