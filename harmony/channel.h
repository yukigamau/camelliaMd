#pragma once
#include <QByteArray>
#include <QDeadlineTimer>
#include <poll.h>
#include <sys/socket.h>
#include <cerrno>

namespace harmony {
// One bounded request and one reply over the only descriptor shared with the child.
inline bool transfer(int fd, char *data, int size, bool writing, QDeadlineTimer timeout)
{
    while (size > 0 && !timeout.hasExpired()) {
        pollfd p{fd, short(writing ? POLLOUT : POLLIN), 0};
        int ready = poll(&p, 1, int(timeout.remainingTime()));
        if (ready < 0 && errno == EINTR) continue;
        if (ready <= 0 || !(p.revents & p.events)) return false;
        auto n = writing ? send(fd, data, size, MSG_DONTWAIT | MSG_NOSIGNAL)
                         : recv(fd, data, size, MSG_DONTWAIT);
        if (n < 0 && (errno == EINTR || errno == EAGAIN)) continue;
        if (n <= 0) return false;
        data += n;
        size -= n;
    }
    return size == 0;
}

inline bool message(int fd, QByteArray &bytes, bool writing, QDeadlineTimer deadline)
{
    if (bytes.size() > 65536) return false;
    quint32 len = bytes.size();
    if (!transfer(fd, reinterpret_cast<char *>(&len), sizeof(len), writing, deadline) || len > 65536)
        return false;
    if (!writing) bytes.resize(len);
    return transfer(fd, bytes.data(), int(len), writing, deadline);
}
}

