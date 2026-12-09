LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)
LOCAL_MODULE := zram_setup
LOCAL_MODULE_TAGS := optional
LOCAL_SRC_FILES := zram_setup.c
include $(BUILD_EXECUTABLE)
