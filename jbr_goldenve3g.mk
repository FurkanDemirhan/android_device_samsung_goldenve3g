#
# Copyright (C) 2013 The CyanogenMod Project
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#      http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#

$(call inherit-product, $(SRC_TARGET_DIR)/product/full_base_telephony.mk)
$(call inherit-product, device/samsung/goldenve3g/goldenve3g.mk)
$(call inherit-product, vendor/jbr/apps/jbr-apps.mk)

PRODUCT_NAME := jbr_goldenve3g
PRODUCT_DEVICE := goldenve3g
PRODUCT_BRAND := samsung
PRODUCT_MANUFACTURER := samsung
PRODUCT_MODEL := GT-I8200Q

# AC1 (docs/04): accept apps whose minSdkVersion is up to 29 although SDK_INT stays 17.
PRODUCT_PROPERTY_OVERRIDES += ro.jbr.compat.maxminsdk=29
# A90-A94 profile-guided AOT: ART sampler + profile-guided recompile (ChatGPT oat 300 -> 95 MB, cold start -30%, ~1% CPU at the 2 ms sampling interval). Default ON for this 1 GB device; the property is the opt-out (setprop persist.jbr.profopt 0).
PRODUCT_PROPERTY_OVERRIDES += persist.jbr.profopt=1
# C64: grant largeHeap (192m) to apps whose Room/Compose DB queries OOM at 96m
PRODUCT_PROPERTY_OVERRIDES += ro.jbr.largeheap_packages=org.fdroid.fdroid

# Dalvik heap for a 1 GB device (docs/08)
PRODUCT_PROPERTY_OVERRIDES += \
    dalvik.vm.heapstartsize=8m \
    dalvik.vm.heapgrowthlimit=96m \
    dalvik.vm.heapsize=192m \
    dalvik.vm.heapminfree=2m \
    dalvik.vm.heapmaxfree=8m \
    dalvik.vm.heaptargetutilization=0.75
