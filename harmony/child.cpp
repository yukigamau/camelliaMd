#include "desktop.h"
#include "channel.h"
#include <AbilityKit/native_child_process.h>
#include <unistd.h>

QByteArray harmony::previewScript(QByteArray input)
{
    if (input.isEmpty() || input.size() > 65536) return {};
    int sockets[2];
    if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sockets)) return {};
    char key[] = "camellia";
    NativeChildProcess_Fd channel{key, sockets[1], nullptr};
    char param[] = "preview";
    NativeChildProcess_Args args{param, {&channel}};
    NativeChildProcess_Options options{NCP_ISOLATION_MODE_ISOLATED, 0};
    int32_t pid = -1;
    auto status = OH_Ability_StartNativeChildProcess("libcamelliaScript.so:CamelliaPreview", args, options, &pid);
    close(sockets[1]);
    QByteArray reply;
    if (status == NCP_NO_ERROR) {
        QDeadlineTimer timeout(2500);
        if (!message(sockets[0], input, true, timeout) || !message(sockets[0], reply, false, timeout)) {
            OH_Ability_KillChildProcess(pid);
            reply.clear();
        }
    } else {
        qWarning("Unable to start isolated preview (%d)", int(status));
    }
    close(sockets[0]);
    return reply;
}

