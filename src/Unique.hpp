// Single-instance handling: first run shows the calendar, running it again
// closes the running one (like gsimplecal).
//
// Uses a pid file protected by flock(). Unlike a SysV semaphore the lock is
// released by the kernel when the process dies, so a crash can never leave a
// stale "already running" state behind.
#ifndef UNIQUE_HPP
#define UNIQUE_HPP

#include <string>

class Unique {
public:
    Unique();
    ~Unique();

    // True if no other instance is running; this process now owns the lock.
    bool acquire();

    // Sends `signal_id` to the instance that owns the lock.
    bool signalOwner(int signal_id);

private:
    int fd_ = -1;
    std::string path_;
};

#endif
