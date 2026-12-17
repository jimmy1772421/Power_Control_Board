#include "telemetry.h"
#include "usb_device.h"
#include <assert.h>
#include <string.h>
USBD_HandleTypeDef hUsbDeviceFS;
uint32_t test_mask;
static uint8_t *active;
static uint16_t active_length;
uint8_t CDC_Transmit_FS(uint8_t *buffer, uint16_t length) {
    assert(test_mask == 1);
    active=buffer; active_length=length;
    ((USBD_CDC_HandleTypeDef *)hUsbDeviceFS.pClassData)->TxState=1;
    return USBD_OK;
}
int main(void) {
    Control c={.state=OFF,.target_v=5,.command_mv=5000};
    Measurements m={.vdda_mv=3300};
    USBD_CDC_HandleTypeDef usb={0};
    assert(!Telemetry_Send(0,0,&m,&c));
    hUsbDeviceFS.dev_state=USBD_STATE_CONFIGURED;
    assert(!Telemetry_Send(0,0,&m,&c));
    hUsbDeviceFS.pClassData=&usb;
    assert(Telemetry_Send(0,0,&m,&c));
    assert(test_mask==0 && active_length>0);
    char saved[512]; memcpy(saved,active,active_length);
    c.target_v=40;
    assert(!Telemetry_Send(100,100,&m,&c));
    assert(!memcmp(saved,active,active_length));
    usb.TxState=0; test_mask=1;
    assert(Telemetry_Send(200,200,NULL,&c));
    assert(test_mask==1); // caller mask is preserved
    hUsbDeviceFS.dev_state=0;
    assert(!Telemetry_Send(300,300,&m,&c));
}
