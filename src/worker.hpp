#pragma once
// A thread with a stack deep enough for the recursive chess search. macOS gives secondary threads only 512 KB, which a
// long line of checks can overflow; Linux defaults to 8 MB and the Windows build asks the linker for the same.
#include <functional>
#include <system_error>
#include <thread>
#include <utility>
#ifdef __APPLE__
#include <pthread.h>
class Worker {
    pthread_t t{}; bool on = false; std::function<void()> f;
    static void* run(void* p) { static_cast<Worker*>(p)->f(); return nullptr; }
public:
    Worker() = default; Worker(const Worker&) = delete; Worker& operator=(const Worker&) = delete;
    void start(std::function<void()> fn) {
        f = std::move(fn); pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 8 << 20);
        int e = pthread_create(&t, &a, run, this); pthread_attr_destroy(&a);
        if (e) throw std::system_error(e, std::generic_category()); on = true;
    }
    bool joinable() const { return on; }
    void join() { pthread_join(t, nullptr); on = false; }
};
#else
class Worker {
    std::thread t;
public:
    void start(std::function<void()> fn) { t = std::thread(std::move(fn)); }
    bool joinable() const { return t.joinable(); }
    void join() { t.join(); }
};
#endif
