#include "Unique.hpp"

#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>

#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

#include <glib.h>
#include <glib/gstdio.h>

Unique::Unique() {
    const gchar* dir = g_get_user_runtime_dir();
    g_mkdir_with_parents(dir, 0700);
    path_ = std::string(dir) + "/hsimplecal.pid";
}

Unique::~Unique() {
    if (fd_ >= 0) close(fd_);
}

bool Unique::acquire() {
    // O_CLOEXEC: programs started through `external_viewer` must not inherit
    // the lock, or they would keep the calendar "running" after it exits.
    fd_ = open(path_.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0600);
    if (fd_ < 0) {
        std::perror("hsimplecal: cannot open pid file");
        return true;  // cannot coordinate; just run
    }
    if (flock(fd_, LOCK_EX | LOCK_NB) == 0) {
        const std::string pid = std::to_string(getpid()) + "\n";
        if (ftruncate(fd_, 0) == 0) {
            if (pwrite(fd_, pid.data(), pid.size(), 0) < 0) std::perror("pwrite");
        }
        return true;
    }
    return errno != EWOULDBLOCK;  // any other error: behave as the only instance
}

bool Unique::signalOwner(int signal_id) {
    // The owner writes its pid right after taking the lock; retry briefly in
    // case we raced with it.
    for (int attempt = 0; attempt < 5; ++attempt) {
        char buf[32] = {0};
        const ssize_t n = pread(fd_, buf, sizeof(buf) - 1, 0);
        const long pid = n > 0 ? std::strtol(buf, nullptr, 10) : 0;
        if (pid > 0 && kill(static_cast<pid_t>(pid), signal_id) == 0) return true;
        usleep(50 * 1000);
    }
    return false;
}
