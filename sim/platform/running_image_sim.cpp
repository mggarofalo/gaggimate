// Fork (spec image-rollback): the simulator's stand-in for lib/ImageRollback/src/RunningImage.cpp. There is no
// bootloader here; the image state comes from GAGGIMATE_SIM_IMAGE (pending, rolled-back; anything else is
// confirmed), so the display's self-test and the web UI's notice can be tried on a desk. Nothing reverts.
#include <RunningImage.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

using image_rollback::ImageState;

ImageState fromEnvironment() {
    const char *value = std::getenv("GAGGIMATE_SIM_IMAGE");
    if (value != nullptr && std::strcmp(value, "pending") == 0)
        return ImageState::Pending;
    if (value != nullptr && std::strcmp(value, "rolled-back") == 0)
        return ImageState::RolledBack;
    return ImageState::Confirmed;
}

std::atomic<ImageState> &cachedState() {
    static std::atomic<ImageState> value{fromEnvironment()};
    return value;
}

} // namespace

namespace running_image {

ImageState state() { return cachedState().load(); }

const char *slot() { return "sim"; }

bool confirm() {
    ImageState expected = ImageState::Pending;
    return cachedState().compare_exchange_strong(expected, ImageState::Confirmed);
}

bool revert() {
    std::printf("[sim] a device would mark this image invalid and restart into the previous one\n");
    return false;
}

void armDeadline(uint32_t, void (*)()) {}
void cancelDeadline() {}

} // namespace running_image
