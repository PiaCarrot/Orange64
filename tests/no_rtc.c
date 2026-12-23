// Simulate a cartridge that does not answer Joybus RTC detection.
// libdragon's actual initialization and time() fallback are left intact.
#include "../.sdk/rdk/src/joybus/joybus_rtc.h"
void __wrap_joybus_rtc_detect_async(joybus_rtc_detect_callback_t cb) {
    cb(false,(joybus_rtc_status_t){0});
}
