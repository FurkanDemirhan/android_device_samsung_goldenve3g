/*
 * Copyright (C) 2026 The JB-Reborn Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#define LOG_TAG "bt_vendor_mrvl"

#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <utils/Log.h>

#include "bt_vendor_lib.h"

#define BT_DEVICE_NODE "/dev/mbtchar0"
#define MBTCHAR_IOCTL_RELEASE _IO('M', 1)

/* Marvell SD8787 vendor-specific HCI opcodes observed in stock bplus.default.so */
#define HCI_CMD_MRVL_VOICE_PATH 0xFC1D
#define HCI_CMD_MRVL_PCM_MODE   0xFC28
#define HCI_CMD_MRVL_PCM_MASTER 0xFC07

typedef struct {
    uint16_t event;
    uint16_t len;
    uint16_t offset;
    uint16_t layer_specific;
} HC_BT_HDR;

#define BT_EVT_TO_BTU_HCI_EVT 0x2000

static const bt_vendor_callbacks_t *bt_vendor_cbacks = NULL;
static int bt_mbt_fd = -1;

static void *mrvl_wireless_handle = NULL;
static int (*fn_bluetooth_enable)(void) = NULL;
static int (*fn_bluetooth_disable)(void) = NULL;
static int (*fn_bt_fm_force_poweroff)(void) = NULL;

static int ensure_mrvl_wireless_loaded(void)
{
    if (fn_bluetooth_enable && fn_bluetooth_disable && fn_bt_fm_force_poweroff) {
        return 0;
    }

    if (!mrvl_wireless_handle) {
        mrvl_wireless_handle = dlopen("/system/lib/libMarvellWireless.so", RTLD_NOW);
        if (!mrvl_wireless_handle) {
            ALOGE("dlopen libMarvellWireless.so failed: %s", dlerror());
            return -1;
        }
    }

    fn_bluetooth_enable = (int (*)(void))dlsym(mrvl_wireless_handle, "bluetooth_enable");
    fn_bluetooth_disable = (int (*)(void))dlsym(mrvl_wireless_handle, "bluetooth_disable");
    fn_bt_fm_force_poweroff = (int (*)(void))dlsym(mrvl_wireless_handle, "bt_fm_force_poweroff");

    if (!fn_bluetooth_enable || !fn_bluetooth_disable || !fn_bt_fm_force_poweroff) {
        ALOGE("Missing symbol in libMarvellWireless.so (%s)", dlerror());
        return -1;
    }

    return 0;
}

static uint16_t read_cmd_complete_opcode(const void *p_mem)
{
    const uint8_t *evt = (const uint8_t *)p_mem;
    /* HC_BT_HDR (8B) + evt_code (1B) + plen (1B) + ncmd (1B) + opcode (2B LE) */
    return (uint16_t)(evt[11] | ((uint16_t)evt[12] << 8));
}

static int send_vendor_hci_cmd(uint16_t opcode, const uint8_t *payload, uint8_t plen,
                               tINT_CMD_CBACK cback)
{
    HC_BT_HDR *p_buf;
    uint8_t *p;

    if (!bt_vendor_cbacks || !bt_vendor_cbacks->alloc ||
        !bt_vendor_cbacks->dealloc || !bt_vendor_cbacks->xmit_cb) {
        ALOGE("send_vendor_hci_cmd: missing callbacks");
        return -1;
    }

    p_buf = (HC_BT_HDR *)bt_vendor_cbacks->alloc((int)(sizeof(HC_BT_HDR) + 3 + plen));
    if (!p_buf) {
        ALOGE("send_vendor_hci_cmd(0x%04x): alloc failed", opcode);
        return -1;
    }

    p_buf->event = BT_EVT_TO_BTU_HCI_EVT;
    p_buf->len = (uint16_t)(3 + plen);
    p_buf->offset = 0;
    p_buf->layer_specific = 0;

    p = (uint8_t *)(p_buf + 1);
    p[0] = (uint8_t)(opcode & 0xff);
    p[1] = (uint8_t)((opcode >> 8) & 0xff);
    p[2] = plen;
    if (plen > 0 && payload) {
        memcpy(p + 3, payload, plen);
    }

    if (!bt_vendor_cbacks->xmit_cb(opcode, p_buf, cback)) {
        ALOGE("send_vendor_hci_cmd(0x%04x): xmit_cb failed", opcode);
        bt_vendor_cbacks->dealloc(p_buf);
        return -1;
    }

    return 0;
}

static void hw_sco_cfg_complete_cb(void *p_mem)
{
    uint16_t opcode = 0;

    if (p_mem) {
        opcode = read_cmd_complete_opcode(p_mem);
        bt_vendor_cbacks->dealloc(p_mem);
    }
    ALOGD("hw_sco_cfg_complete_cb: opcode=0x%04x", opcode);

    if (bt_vendor_cbacks && bt_vendor_cbacks->scocfg_cb) {
        bt_vendor_cbacks->scocfg_cb(opcode == HCI_CMD_MRVL_PCM_MASTER
                                        ? BT_VND_OP_RESULT_SUCCESS
                                        : BT_VND_OP_RESULT_FAIL);
    }
}

static void hw_sco_cfg_pcm_mode_cb(void *p_mem)
{
    uint16_t opcode = 0;
    static const uint8_t pcm_master_param[1] = {0x00};

    if (p_mem) {
        opcode = read_cmd_complete_opcode(p_mem);
        bt_vendor_cbacks->dealloc(p_mem);
    }
    ALOGD("hw_sco_cfg_pcm_mode_cb: opcode=0x%04x", opcode);

    if (opcode == HCI_CMD_MRVL_PCM_MODE &&
        send_vendor_hci_cmd(HCI_CMD_MRVL_PCM_MASTER, pcm_master_param,
                            sizeof(pcm_master_param), hw_sco_cfg_complete_cb) == 0) {
        return;
    }

    if (bt_vendor_cbacks && bt_vendor_cbacks->scocfg_cb) {
        bt_vendor_cbacks->scocfg_cb(BT_VND_OP_RESULT_FAIL);
    }
}

static void hw_sco_cfg_voice_path_cb(void *p_mem)
{
    uint16_t opcode = 0;
    static const uint8_t pcm_mode_param[3] = {0x03, 0x00, 0x03};

    if (p_mem) {
        opcode = read_cmd_complete_opcode(p_mem);
        bt_vendor_cbacks->dealloc(p_mem);
    }
    ALOGD("hw_sco_cfg_voice_path_cb: opcode=0x%04x", opcode);

    if (opcode == HCI_CMD_MRVL_VOICE_PATH &&
        send_vendor_hci_cmd(HCI_CMD_MRVL_PCM_MODE, pcm_mode_param,
                            sizeof(pcm_mode_param), hw_sco_cfg_pcm_mode_cb) == 0) {
        return;
    }

    if (bt_vendor_cbacks && bt_vendor_cbacks->scocfg_cb) {
        bt_vendor_cbacks->scocfg_cb(BT_VND_OP_RESULT_FAIL);
    }
}

static int bt_vnd_mrvl_power_ctrl(int state)
{
    int ret;
    int attempt;

    if (ensure_mrvl_wireless_loaded() < 0) {
        return -1;
    }

    if (state == BT_VND_PWR_OFF) {
        ALOGD("power off BT");
        ret = fn_bluetooth_disable();
        if (ret != 0) {
            ALOGE("bluetooth_disable failed (ret=0x%x), forcing poweroff", ret);
            ret = fn_bt_fm_force_poweroff();
        }
        return (ret == 0) ? 0 : -1;
    }

    if (state == BT_VND_PWR_ON) {
        int wait_i;
        ALOGD("power on BT");
        for (attempt = 0; attempt < 3; attempt++) {
            ret = fn_bluetooth_enable();
            if (ret == 0) {
                /* Wait for kernel/ueventd to create and chmod /dev/mbtchar0 */
                for (wait_i = 0; wait_i < 60; wait_i++) {
                    if (access(BT_DEVICE_NODE, R_OK | W_OK) == 0) {
                        return 0;
                    }
                    usleep(50000);
                }
                ALOGW("%s not ready within 3s after bluetooth_enable: %s (%d)",
                      BT_DEVICE_NODE, strerror(errno), errno);
                return 0;
            }
            ALOGW("bluetooth_enable attempt %d failed (ret=0x%x)", attempt + 1, ret);
            if (fn_bt_fm_force_poweroff() != 0) {
                break;
            }
        }
        fn_bluetooth_disable();
        return -1;
    }

    ALOGW("unknown power state %d", state);
    return -1;
}

static int bt_vnd_mrvl_init(const bt_vendor_callbacks_t *p_cb, unsigned char *local_bdaddr)
{
    (void)local_bdaddr;
    if (!p_cb) {
        ALOGE("bt_vnd_mrvl_init: NULL callbacks");
        return -1;
    }
    bt_vendor_cbacks = p_cb;
    ALOGI("bt_vnd_mrvl_init done");
    return 0;
}

static int bt_vnd_mrvl_op(bt_vendor_opcode_t opcode, void *param)
{
    switch (opcode) {
    case BT_VND_OP_POWER_CTRL:
        if (!param) {
            return -1;
        }
        return bt_vnd_mrvl_power_ctrl(*(int *)param);

    case BT_VND_OP_FW_CFG:
        /* SD8787 firmware is loaded by MarvellWirelessDaemon / mbt8xxx. */
        if (bt_vendor_cbacks && bt_vendor_cbacks->fwcfg_cb) {
            bt_vendor_cbacks->fwcfg_cb(BT_VND_OP_RESULT_SUCCESS);
        }
        return 0;

    case BT_VND_OP_SCO_CFG: {
        static const uint8_t voice_path_param[1] = {0x01};
        if (send_vendor_hci_cmd(HCI_CMD_MRVL_VOICE_PATH, voice_path_param,
                                sizeof(voice_path_param), hw_sco_cfg_voice_path_cb) == 0) {
            return 0;
        }
        if (bt_vendor_cbacks && bt_vendor_cbacks->scocfg_cb) {
            bt_vendor_cbacks->scocfg_cb(BT_VND_OP_RESULT_FAIL);
        }
        return -1;
    }

    case BT_VND_OP_USERIAL_OPEN: {
        int (*fd_array)[CH_MAX] = (int (*)[CH_MAX])param;
        int i, retry;

        if (!fd_array) {
            return -1;
        }
        for (retry = 0; retry < 40; retry++) {
            bt_mbt_fd = open(BT_DEVICE_NODE, O_RDWR);
            if (bt_mbt_fd >= 0) {
                break;
            }
            if (errno != ENOENT && errno != EACCES && errno != EAGAIN && errno != ENXIO) {
                break;
            }
            usleep(50000);
        }
        if (bt_mbt_fd < 0) {
            ALOGE("open %s failed: %s (%d)", BT_DEVICE_NODE, strerror(errno), errno);
            return -1;
        }
        ALOGI("opened %s fd=%d", BT_DEVICE_NODE, bt_mbt_fd);
        for (i = 0; i < CH_MAX; i++) {
            (*fd_array)[i] = bt_mbt_fd;
        }
        return 1;
    }

    case BT_VND_OP_USERIAL_CLOSE:
        if (bt_mbt_fd >= 0) {
            int arg = 0;
            if (ioctl(bt_mbt_fd, MBTCHAR_IOCTL_RELEASE, &arg) < 0) {
                ALOGW("MBTCHAR_IOCTL_RELEASE failed: %s (%d)", strerror(errno), errno);
            }
            usleep(1000);
            if (close(bt_mbt_fd) < 0) {
                ALOGE("close %s failed: %s (%d)", BT_DEVICE_NODE, strerror(errno), errno);
                bt_mbt_fd = -1;
                return -1;
            }
            bt_mbt_fd = -1;
        }
        return 0;

    case BT_VND_OP_GET_LPM_IDLE_TIMEOUT:
        if (param) {
            *((uint32_t *)param) = 0;
        }
        return 0;

    case BT_VND_OP_LPM_SET_MODE:
        if (bt_vendor_cbacks && bt_vendor_cbacks->lpm_cb) {
            bt_vendor_cbacks->lpm_cb(BT_VND_OP_RESULT_SUCCESS);
        }
        return 0;

    case BT_VND_OP_LPM_WAKE_SET_STATE:
        return 0;

    default:
        ALOGW("unhandled vendor opcode %d", opcode);
        return -1;
    }
}

static void bt_vnd_mrvl_cleanup(void)
{
    bt_vendor_cbacks = NULL;
}

const bt_vendor_interface_t BLUETOOTH_VENDOR_LIB_INTERFACE = {
    sizeof(bt_vendor_interface_t),
    bt_vnd_mrvl_init,
    bt_vnd_mrvl_op,
    bt_vnd_mrvl_cleanup
};
