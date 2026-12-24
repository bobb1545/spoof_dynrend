# VK_LAYER_SPOOF_DYNREND

A Vulkan implicit layer that **spoofs an older Vulkan API version** and
**hides the `VK_KHR_dynamic_rendering` family of extensions / features** from
the application.

Its purpose is to exercise **fallback / compatibility code paths** in your
renderer without needing access to old hardware or an old driver. Useful when you want to verify that your `vkCmdBeginRenderPass` /
render-pass-based fallback still works after you've ported everything to
dynamic rendering.

---

## What it does

The layer intercepts the following entry points instance / physical-device
level and rewrites their results on the way back to the application:

| Function | Behavior |
|---|---|
| `vkEnumerateInstanceVersion` | Returns `SPOOF_API_VERSION` (default `1.2.0`). |
| `vkGetPhysicalDeviceProperties` / `...Properties2` | Clamps `apiVersion` to `SPOOF_API_VERSION`. |
| `vkEnumerateDeviceExtensionProperties` | Removes the extensions listed below from the returned list. |
| `vkGetPhysicalDeviceFeatures2` / `...2KHR` | Forces the dynamic-rendering feature bits to `VK_FALSE`. |

Extensions hidden from the device extension list:

- `VK_KHR_dynamic_rendering`
- `VK_KHR_dynamic_rendering_local_read`
- `VK_EXT_dynamic_rendering_unused_attachments`

Feature structs cleared in `VkPhysicalDeviceFeatures2::pNext`:

- `VkPhysicalDeviceDynamicRenderingFeatures::dynamicRendering`
- `VkPhysicalDeviceVulkan13Features::dynamicRendering`
- `VkPhysicalDeviceDynamicRenderingLocalReadFeaturesKHR::dynamicRenderingLocalRead`
- `VkPhysicalDeviceDynamicRenderingUnusedAttachmentsFeaturesEXT::dynamicRenderingUnusedAttachments`

Everything else is passed through to the next layer / driver unchanged.

---

## Important limitations

Read these before opening an issue:


- **Application API version is not rewritten.** If `pApplicationInfo->apiVersion`
  is higher than `SPOOF_API_VERSION`, the layer logs a warning to `stderr` and
  lets the next layer/driver decide. Creation may fail with
  `VK_ERROR_INCOMPATIBLE_DRIVER`; that is expected.
- **Not thread-safe for instance creation / destruction.** Don't race
  `vkCreateInstance` / `vkDestroyInstance` against anything. Multiple
  instances work sequentially; physical-device lookups resolve against the
  most recently created instance.
- **Does not fake hardware capabilities.** It only lies about the API version
  and the two things above. `deviceName`, `driverVersion`, queue families,
  memory heaps, etc. are reported verbatim.
- **Does not prevent the application from using an unexposed extension.**
  If your app blindly enables `VK_KHR_dynamic_rendering` without querying it,
  `vkCreateDevice` will fail with `VK_ERROR_EXTENSION_NOT_PRESENT`. That is
  the intended outcome — the app is *supposed* to query the extension list
  before enabling it.
- **No validation of `pNext` chain ordering or sType correctness** beyond what
  the next layer / driver does.

---

## Building with CMake

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
cmake --install build
```

Requirements:

- CMake ≥ 3.16
- Vulkan headers (`vulkan.h`, `vk_layer.h`)

### Output

| Platform | Library | Manifest |
|---|---|---|
| Linux   | `libspoof_dynrend.so` | `VK_LAYER_SPOOF_DYNREND.json` |
| Windows | `spoof_dynrend.dll`   | `VK_LAYER_SPOOF_DYNREND.json` |


---

## Enabling the layer

Because this is an **implicit layer**, the loader picks it up automatically
once its manifest is registered. To make sure it is active, run:

```bash
vulkaninfo --summary
```

and grep for `apiVersion`.

To *disable* it without uninstalling, set:

```bash
DISABLE_LAYER_SPOOF_DYNREND=1 ./your_app
```

To force it on explicitly:

```bash
VK_INSTANCE_LAYERS=VK_LAYER_SPOOF_DYNREND ./your_app
```

### Running without installing (via environment variables)

You can run the layer directly from the build directory without copying the
library and manifest into system paths. The manifest uses a relative
`library_path` (`./libspoof_dynrend.so` / `./spoof_dynrend.dll`), so just keep
both files in the same directory (for example, `build/`):

```bash
# Linux / macOS
VK_LAYER_PATH="$PWD/build" \
VK_INSTANCE_LAYERS=VK_LAYER_SPOOF_DYNREND \
./your_app
```

```powershell
# Windows (PowerShell)
$env:VK_LAYER_PATH = "$PWD\build"
$env:VK_INSTANCE_LAYERS = "VK_LAYER_SPOOF_DYNREND"
.\your_app.exe
```

On Vulkan Loader 1.3.234+ you can use `VK_ADD_LAYER_PATH` instead of
`VK_LAYER_PATH` to avoid overriding the existing layer search path:

```bash
VK_ADD_LAYER_PATH="$PWD/build" \
VK_INSTANCE_LAYERS=VK_LAYER_SPOOF_DYNREND \
./your_app
```

When launched this way the layer applies only to that process. Note that
`DISABLE_LAYER_SPOOF_DYNREND` is only relevant for the globally installed
implicit layer; explicit `VK_INSTANCE_LAYERS` takes precedence.

---

## Configuration

Open `main.c` and edit:

```c
#define SPOOF_API_VERSION VK_MAKE_API_VERSION(0, 1, 2, 0)
```

Rebuild after changing.

---

## When *not* to use this

- To work around a bug in a real driver. Fix the bug or pin the driver.
- In production. This is a debugging/testing tool.
- To hide extensions from untrusted input. Anyone can unset the env var.

---

## License

Apache 2.0. See `LICENSE`.
