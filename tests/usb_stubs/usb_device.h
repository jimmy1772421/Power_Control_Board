#ifndef USB_DEVICE_STUB_H
#define USB_DEVICE_STUB_H
#include <stdint.h>
typedef struct { uint32_t TxState; } USBD_CDC_HandleTypeDef;
typedef struct { int dev_state; void *pClassData; } USBD_HandleTypeDef;
enum { USBD_STATE_CONFIGURED = 3, USBD_OK = 0, USBD_BUSY = 1 };
extern uint32_t test_mask;
static inline uint32_t __get_PRIMASK(void) { return test_mask; }
static inline void __disable_irq(void) { test_mask=1; }
static inline void __set_PRIMASK(uint32_t mask) { test_mask=mask; }
#endif
