#ifdef THERMOSTAT_MATTER
#include <esp_arduino_version.h>
#include <esp_heap_caps.h>
#include <cstddef>

// Core 3.3.8's libbt.a fixes NimBLE host allocations to INTERNAL. These are
// the same general host allocators used by the SDK's EXTERNAL allocation mode.
// The separately named *_internal allocators and controller/DMA allocations
// must remain untouched. Re-audit libbt.a call sites when upgrading the SDK.
static_assert(ESP_ARDUINO_VERSION == ESP_ARDUINO_VERSION_VAL(3, 3, 8),
              "Re-audit the NimBLE host allocator wrappers for this SDK");
extern "C" void* __wrap_bt_osi_mem_calloc(size_t count, size_t size) {
 return heap_caps_calloc(count, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
}
extern "C" void* __wrap_bt_osi_mem_malloc(size_t size) {
 return heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
}
#endif
