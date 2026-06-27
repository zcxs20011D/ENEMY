# 仅编译64位arm，全部新款手机通用
APP_ABI := arm64-v8a
# 最低安卓版本，兼容三角洲全机型
APP_PLATFORM := android-24
# 使用clang官方编译器
NDK_TOOLCHAIN_VERSION := clang
# 全局开启C++异常支持
APP_CPPFLAGS += -fexceptions
# 静态C++运行库，避免游戏缺少依赖闪退
APP_STL := c++_static