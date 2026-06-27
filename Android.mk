LOCAL_PATH := $(call my-dir)
include $(CLEAR_VARS)
LOCAL_MODULE := enemy_draw_lib
LOCAL_SRC_FILES := luna_enemy_final.cpp
LOCAL_LDLIBS += -llog -ldl -lGLESv3 -lEGL -lOpenSLES
LOCAL_CPPFLAGS += -std=c++17 -fexceptions -frtti
LOCAL_STATIC_LIBRARIES := c++_static
include $(BUILD_SHARED_LIBRARY)