#include "mil1553/compat.hpp"

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <process.h>
#else
#include <pthread.h>
#include <sys/time.h>
#include <unistd.h>
#include <errno.h>
#endif

namespace mil1553 {

#if defined(_WIN32)

long atomic_increment(long* value) {
    return InterlockedIncrement(value);
}

long atomic_decrement(long* value) {
    return InterlockedDecrement(value);
}

AtomicBool::AtomicBool(bool value) : value_(value ? 1 : 0) {}

bool AtomicBool::load() const {
    return value_ != 0;
}

void AtomicBool::store(bool value) {
    InterlockedExchange(&value_, value ? 1 : 0);
}

struct MutexImpl {
    CRITICAL_SECTION section;
};

Mutex::Mutex() : impl_(new MutexImpl) {
    InitializeCriticalSection(&static_cast<MutexImpl*>(impl_)->section);
}

Mutex::~Mutex() {
    DeleteCriticalSection(&static_cast<MutexImpl*>(impl_)->section);
    delete static_cast<MutexImpl*>(impl_);
}

void Mutex::lock() {
    EnterCriticalSection(&static_cast<MutexImpl*>(impl_)->section);
}

void Mutex::unlock() {
    LeaveCriticalSection(&static_cast<MutexImpl*>(impl_)->section);
}

struct EventImpl {
    HANDLE handle;
};

Event::Event() : impl_(new EventImpl) {
    static_cast<EventImpl*>(impl_)->handle = CreateEvent(0, FALSE, FALSE, 0);
}

Event::~Event() {
    if (static_cast<EventImpl*>(impl_)->handle != 0) {
        CloseHandle(static_cast<EventImpl*>(impl_)->handle);
    }
    delete static_cast<EventImpl*>(impl_);
}

void Event::signal() {
    SetEvent(static_cast<EventImpl*>(impl_)->handle);
}

bool Event::wait(unsigned long timeout_ms) {
    return WaitForSingleObject(static_cast<EventImpl*>(impl_)->handle, timeout_ms) ==
           WAIT_OBJECT_0;
}

U64 now_us() {
    static bool initialized = false;
    static __int64 frequency = 0;
    static LARGE_INTEGER start;
    if (!initialized) {
        LARGE_INTEGER value;
        QueryPerformanceFrequency(&value);
        frequency = value.QuadPart;
        QueryPerformanceCounter(&start);
        initialized = true;
    }
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    const __int64 elapsed = counter.QuadPart - start.QuadPart;
    return static_cast<U64>((static_cast<double>(elapsed) * 1000000.0) /
                            static_cast<double>(frequency));
}

unsigned long now_ms() {
    return static_cast<unsigned long>(now_us() / 1000);
}

void sleep_ms(unsigned long milliseconds) {
    Sleep(milliseconds);
}

unsigned int __stdcall Thread::entry(void* argument) {
    Thread* thread = static_cast<Thread*>(argument);
    if (thread->function_ != 0) thread->function_(thread->argument_);
    return 0;
}

Thread::Thread() : handle_(0), function_(0), argument_(0), joinable_(false) {}

Thread::~Thread() {
    if (joinable_) join();
}

bool Thread::start(ThreadFunc function, void* argument) {
    if (joinable_ || function == 0) return false;
    function_ = function;
    argument_ = argument;
    unsigned int id = 0;
    handle_ = reinterpret_cast<void*>(_beginthreadex(0, 0, &Thread::entry, this, 0, &id));
    if (handle_ == 0) return false;
    joinable_ = true;
    return true;
}

void Thread::join() {
    if (!joinable_) return;
    WaitForSingleObject(static_cast<HANDLE>(handle_), INFINITE);
    CloseHandle(static_cast<HANDLE>(handle_));
    handle_ = 0;
    joinable_ = false;
}

void Thread::detach() {
    if (!joinable_) return;
    CloseHandle(static_cast<HANDLE>(handle_));
    handle_ = 0;
    joinable_ = false;
}

bool Thread::joinable() const {
    return joinable_;
}

struct DetachedTask {
    ThreadFunc function;
    void* argument;
};

static unsigned int __stdcall detached_entry(void* argument) {
    DetachedTask* task = static_cast<DetachedTask*>(argument);
    task->function(task->argument);
    delete task;
    return 0;
}

void start_detached_thread(ThreadFunc function, void* argument) {
    DetachedTask* task = new DetachedTask;
    task->function = function;
    task->argument = argument;
    unsigned int id = 0;
    HANDLE handle = reinterpret_cast<HANDLE>(
        _beginthreadex(0, 0, &detached_entry, task, 0, &id));
    if (handle == 0) {
        delete task;
        return;
    }
    CloseHandle(handle);
}

#else

long atomic_increment(long* value) {
    return __sync_add_and_fetch(value, 1);
}

long atomic_decrement(long* value) {
    return __sync_sub_and_fetch(value, 1);
}

AtomicBool::AtomicBool(bool value) : value_(value ? 1 : 0) {}

bool AtomicBool::load() const {
    return __sync_fetch_and_add(const_cast<long*>(&value_), 0) != 0;
}

void AtomicBool::store(bool value) {
    __sync_lock_test_and_set(&value_, value ? 1 : 0);
}

struct MutexImpl {
    pthread_mutex_t mutex;
};

Mutex::Mutex() : impl_(new MutexImpl) {
    pthread_mutex_init(&static_cast<MutexImpl*>(impl_)->mutex, 0);
}

Mutex::~Mutex() {
    pthread_mutex_destroy(&static_cast<MutexImpl*>(impl_)->mutex);
    delete static_cast<MutexImpl*>(impl_);
}

void Mutex::lock() {
    pthread_mutex_lock(&static_cast<MutexImpl*>(impl_)->mutex);
}

void Mutex::unlock() {
    pthread_mutex_unlock(&static_cast<MutexImpl*>(impl_)->mutex);
}

struct EventImpl {
    pthread_mutex_t mutex;
    pthread_cond_t condition;
    bool signaled;
};

Event::Event() : impl_(new EventImpl) {
    EventImpl* event = static_cast<EventImpl*>(impl_);
    pthread_mutex_init(&event->mutex, 0);
    pthread_cond_init(&event->condition, 0);
    event->signaled = false;
}

Event::~Event() {
    EventImpl* event = static_cast<EventImpl*>(impl_);
    pthread_cond_destroy(&event->condition);
    pthread_mutex_destroy(&event->mutex);
    delete event;
}

void Event::signal() {
    EventImpl* event = static_cast<EventImpl*>(impl_);
    pthread_mutex_lock(&event->mutex);
    event->signaled = true;
    pthread_cond_signal(&event->condition);
    pthread_mutex_unlock(&event->mutex);
}

bool Event::wait(unsigned long timeout_ms) {
    EventImpl* event = static_cast<EventImpl*>(impl_);
    pthread_mutex_lock(&event->mutex);
    if (!event->signaled) {
        struct timeval now;
        gettimeofday(&now, 0);
        unsigned long add_seconds =
            timeout_ms / 1000UL + static_cast<unsigned long>(now.tv_usec / 1000000UL);
        unsigned long add_microseconds =
            static_cast<unsigned long>(now.tv_usec % 1000000UL) + (timeout_ms % 1000UL) * 1000UL;
        if (add_microseconds >= 1000000UL) {
            add_microseconds -= 1000000UL;
            ++add_seconds;
        }
        struct timespec deadline;
        deadline.tv_sec = now.tv_sec + static_cast<time_t>(add_seconds);
        deadline.tv_nsec = static_cast<long>(add_microseconds) * 1000L;
        while (!event->signaled) {
            int rc = pthread_cond_timedwait(&event->condition, &event->mutex, &deadline);
            if (rc == ETIMEDOUT) break;
        }
    }
    bool result = event->signaled;
    event->signaled = false;
    pthread_mutex_unlock(&event->mutex);
    return result;
}

U64 now_us() {
    static U64 start = 0;
    struct timeval now;
    gettimeofday(&now, 0);
    const U64 current = static_cast<U64>(now.tv_sec) * 1000000U +
                        static_cast<U64>(now.tv_usec);
    if (start == 0) start = current;
    return current - start;
}

unsigned long now_ms() {
    return static_cast<unsigned long>(now_us() / 1000);
}

void sleep_ms(unsigned long milliseconds) {
    usleep(milliseconds * 1000UL);
}

void* Thread::entry(void* argument) {
    Thread* thread = static_cast<Thread*>(argument);
    if (thread->function_ != 0) thread->function_(thread->argument_);
    return 0;
}

Thread::Thread() : handle_(0), function_(0), argument_(0), joinable_(false) {}

Thread::~Thread() {
    if (joinable_) join();
}

bool Thread::start(ThreadFunc function, void* argument) {
    if (joinable_ || function == 0) return false;
    function_ = function;
    argument_ = argument;
    pthread_t* handle = new pthread_t;
    if (pthread_create(handle, 0, &Thread::entry, this) != 0) {
        delete handle;
        return false;
    }
    handle_ = handle;
    joinable_ = true;
    return true;
}

void Thread::join() {
    if (!joinable_) return;
    pthread_join(*static_cast<pthread_t*>(handle_), 0);
    delete static_cast<pthread_t*>(handle_);
    handle_ = 0;
    joinable_ = false;
}

void Thread::detach() {
    if (!joinable_) return;
    pthread_detach(*static_cast<pthread_t*>(handle_));
    delete static_cast<pthread_t*>(handle_);
    handle_ = 0;
    joinable_ = false;
}

bool Thread::joinable() const {
    return joinable_;
}

struct DetachedTask {
    ThreadFunc function;
    void* argument;
};

static void* detached_entry(void* argument) {
    DetachedTask* task = static_cast<DetachedTask*>(argument);
    task->function(task->argument);
    delete task;
    return 0;
}

void start_detached_thread(ThreadFunc function, void* argument) {
    DetachedTask* task = new DetachedTask;
    task->function = function;
    task->argument = argument;
    pthread_t handle;
    if (pthread_create(&handle, 0, &detached_entry, task) != 0) {
        delete task;
        return;
    }
    pthread_detach(handle);
}

#endif

} // namespace mil1553
