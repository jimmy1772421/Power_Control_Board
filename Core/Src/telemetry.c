//
// Created by Jimmy on 2026/11/12.
//

#include "telemetry.h"

#include "usb_device.h"
#include "usbd_cdc_if.h"

#include <stdio.h>
#include <string.h>

extern USBD_HandleTypeDef hUsbDeviceFS;

#define TELEMETRY_BUFFER_SIZE 512U

// Must remain valid until the USB transfer finishes.
static uint8_t tx_buffer[TELEMETRY_BUFFER_SIZE];

bool Telemetry_Send(uint32_t now, uint32_t sample_ms,
                    const Measurements *m, const Control *c)
{
    static uint32_t sequence;
    char line[TELEMETRY_BUFFER_SIZE];
    size_t length = Telemetry_Format(line, sizeof line, sequence++, now,
                                     sample_ms, m, c);
    if (!length) return false;

    bool accepted = false;

    // Briefly protect the state check and submission from USB
    // reset/disconnect interrupts changing the class data midway.
    uint32_t saved_primask = __get_PRIMASK();
    __disable_irq();

    if (hUsbDeviceFS.dev_state == USBD_STATE_CONFIGURED) {
        USBD_CDC_HandleTypeDef *cdc =
            (USBD_CDC_HandleTypeDef *)hUsbDeviceFS.pClassData;

        if (cdc != NULL && cdc->TxState == 0U) {
            memcpy(tx_buffer, line, (size_t)length);

            accepted = (
                CDC_Transmit_FS(tx_buffer, (uint16_t)length)
                == USBD_OK
            );
        }
    }

    __set_PRIMASK(saved_primask);

    return accepted;
}
