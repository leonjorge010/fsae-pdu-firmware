/*
 * usb_gate.c - gates the USB D+ pull-up on VBUS. See usb_gate.h.
 */
#include "usb_gate.h"

#include "main.h"

void usb_gate_init(void)
{
#if USB_DEVICE_ENABLE
    usb_connect_update(false);
#else
    /* A system reset already leaves USB like this, but a jump from the ROM
     * USB bootloader does not. Reset clears DPPU, and holding it keeps DPPU
     * clear even if something turns the USB clock on. */
    __HAL_RCC_USB_FORCE_RESET();
    __HAL_RCC_USB_CLK_DISABLE();
#endif
}

void usb_connect_update(bool vbus_present)
{
#if USB_DEVICE_ENABLE
    /* USB registers are not accessible without the clock, or while the
     * peripheral is held in reset. */
    if (__HAL_RCC_USB_IS_CLK_DISABLED() ||
        ((RCC->APBRSTR1 & RCC_APBRSTR1_USBRST) != 0u)) {
        return;
    }
    /* Compared with the register, not a saved state, so a DPPU set behind
     * the gate's back is cleared on the next pass without VBUS. */
    const bool connected = (USB_DRD_FS->BCDR & USB_BCDR_DPPU) != 0u;
    if (vbus_present && !connected) {
        SET_BIT(USB_DRD_FS->BCDR, USB_BCDR_DPPU);
    } else if (!vbus_present && connected) {
        CLEAR_BIT(USB_DRD_FS->BCDR, USB_BCDR_DPPU);
    }
#else
    (void)vbus_present;
#endif
}
