#include <napi/native_api.h>
#include <mutex>
#include <unistd.h>
#include <cstdint>

namespace {
std::mutex guard;
void *context = nullptr;
void (*postBack)(void *) = nullptr;

napi_value onBack(napi_env env, napi_callback_info) {
    bool handled;
    {
        std::lock_guard lock(guard);
        handled = postBack != nullptr;
        if (handled) postBack(context);
    }
    napi_value result;
    napi_get_boolean(env, handled, &result);
    return result;
}

napi_threadsafe_function picker = nullptr;
void (*deliver)(uint32_t, int) = nullptr;

void invokePicker(napi_env env, napi_value callback, void *, void *data) {
    if (!env || !callback) return;
    napi_value arg, receiver;
    napi_create_uint32(env, reinterpret_cast<uintptr_t>(data), &arg);
    napi_get_undefined(env, &receiver);
    if (napi_call_function(env, receiver, callback, 1, &arg, nullptr) != napi_ok) {
        std::lock_guard lock(guard);
        if (deliver) deliver(reinterpret_cast<uintptr_t>(data), -2);
    }
}

napi_value registerPhotoPicker(napi_env env, napi_callback_info info) {
    napi_value fn, name;
    size_t count = 1;
    if (napi_get_cb_info(env, info, &count, &fn, nullptr, nullptr) != napi_ok || !count) return nullptr;
    napi_create_string_utf8(env, "camelliaPhoto", NAPI_AUTO_LENGTH, &name);
    napi_threadsafe_function next = nullptr;
    if (napi_create_threadsafe_function(env, fn, nullptr, name, 0, 1, nullptr, nullptr,
                                        nullptr, invokePicker, &next) != napi_ok) return nullptr;
    napi_unref_threadsafe_function(env, next);
    std::lock_guard lock(guard);
    if (picker) napi_release_threadsafe_function(picker, napi_tsfn_release);
    picker = next;
    return nullptr;
}

napi_value photoResult(napi_env env, napi_callback_info info) {
    napi_value args[2];
    size_t count = 2;
    uint32_t id;
    int32_t fd;
    if (napi_get_cb_info(env, info, &count, args, nullptr, nullptr) != napi_ok || count != 2 ||
        napi_get_value_uint32(env, args[0], &id) != napi_ok ||
        napi_get_value_int32(env, args[1], &fd) != napi_ok) return nullptr;
    std::lock_guard lock(guard);
    if (deliver) {
        if (fd >= 0 && (fd = dup(fd)) < 0) fd = -2;
        deliver(id, fd);
    }
    return nullptr;
}

napi_value init(napi_env env, napi_value exports) {
    napi_property_descriptor methods[] = {
        {"onBack", nullptr, onBack, nullptr, nullptr, nullptr, napi_default, nullptr},
        {"registerPhotoPicker", nullptr, registerPhotoPicker, nullptr, nullptr, nullptr, napi_default, nullptr},
        {"photoResult", nullptr, photoResult, nullptr, nullptr, nullptr, napi_default, nullptr}
    };
    napi_define_properties(env, exports, 3, methods);
    return exports;
}
napi_module bridge{1, 0, nullptr, init, "camelliaBack", nullptr, {nullptr}};
}

extern "C" __attribute__((constructor)) void registerCamelliaBack() {
    napi_module_register(&bridge);
}

extern "C" __attribute__((visibility("default")))
void setSettingsBackHandler(void *target, void (*handler)(void *)) {
    std::lock_guard lock(guard);
    context = target;
    postBack = handler;
}

extern "C" __attribute__((visibility("default")))
bool requestPhoto(uint32_t id, void (*callback)(uint32_t, int)) {
    std::lock_guard lock(guard);
    deliver = callback;
    return picker && napi_call_threadsafe_function(picker, reinterpret_cast<void *>(uintptr_t(id)),
                                                    napi_tsfn_nonblocking) == napi_ok;
}
