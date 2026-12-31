#ifndef MIL1553_COMPAT_HPP
#define MIL1553_COMPAT_HPP

// Minimal C++98/Win32 compatibility layer for the Visual C++ 6.0 target.
// The modern build keeps using the standard C++17 facilities; this header is
// only used by the legacy/VC6 tree.

#include <cstddef>
#include <stddef.h>
#include <float.h>
#include <string>
#include <sstream>

// This tree is compiled as C++98 (VC6 on Windows, g++ -std=c++98 on the
// validation host). The original C++17 sources used these tokens; map them to
// their C++98 equivalents. They are never included by the modern build.
#define constexpr const
#define nullptr 0
#define override
#define final
#define noexcept

namespace mil1553 {

typedef unsigned char U8;
typedef unsigned short U16;
typedef unsigned int U32;
#if defined(_MSC_VER)
typedef unsigned __int64 U64;
#else
typedef unsigned long long U64;
#endif
typedef long IntPtr;

// Fixed-size array replacing std::array. The default constructor value-
// initialises all elements, which is what the CMDENTRY/word tables rely on.
template <typename T, size_t N>
class Array {
public:
    Array() {
        for (size_t i = 0; i < N; ++i) data_[i] = T();
    }

    T& operator[](size_t i) { return data_[i]; }
    const T& operator[](size_t i) const { return data_[i]; }
    size_t size() const { return N; }
    T* data() { return data_; }
    const T* data() const { return data_; }
    T* begin() { return data_; }
    T* end() { return data_ + N; }
    const T* begin() const { return data_; }
    const T* end() const { return data_ + N; }
    void fill(const T& value) {
        for (size_t i = 0; i < N; ++i) data_[i] = value;
    }

private:
    T data_[N];
};

long atomic_increment(long* value);
long atomic_decrement(long* value);

// C++98 shared pointer with an external reference count. It is sufficient for
// the server's connection and pending-transfer lifetimes.
template <typename T>
class SharedPtr {
public:
    SharedPtr() : pointer_(0), count_(0) {}
    explicit SharedPtr(T* pointer) : pointer_(pointer), count_(0) {
        if (pointer_ != 0) count_ = new long(1);
    }
    SharedPtr(const SharedPtr& other) : pointer_(other.pointer_), count_(other.count_) {
        if (count_ != 0) atomic_increment(count_);
    }
    ~SharedPtr() { release(); }

    SharedPtr& operator=(const SharedPtr& other) {
        if (this != &other) {
            release();
            pointer_ = other.pointer_;
            count_ = other.count_;
            if (count_ != 0) atomic_increment(count_);
        }
        return *this;
    }

    T* get() const { return pointer_; }
    T* operator->() const { return pointer_; }
    T& operator*() const { return *pointer_; }
    operator bool() const { return pointer_ != 0; }
    bool operator==(const SharedPtr& other) const { return pointer_ == other.pointer_; }
    bool operator!=(const SharedPtr& other) const { return pointer_ != other.pointer_; }

private:
    void release() {
        if (count_ != 0 && atomic_decrement(count_) == 0) {
            delete pointer_;
            delete count_;
        }
        pointer_ = 0;
        count_ = 0;
    }

    T* pointer_;
    long* count_;
};

template <typename T>
SharedPtr<T> makeShared() {
    return SharedPtr<T>(new T());
}

class Mutex {
public:
    Mutex();
    ~Mutex();
    void lock();
    void unlock();

private:
    Mutex(const Mutex&);
    Mutex& operator=(const Mutex&);
    void* impl_;
};

class LockGuard {
public:
    explicit LockGuard(Mutex& mutex) : mutex_(mutex) { mutex_.lock(); }
    ~LockGuard() { mutex_.unlock(); }

private:
    LockGuard(const LockGuard&);
    LockGuard& operator=(const LockGuard&);
    Mutex& mutex_;
};

// Auto-reset event. wait() returns true when signalled, false on timeout.
class Event {
public:
    Event();
    ~Event();
    void signal();
    bool wait(unsigned long timeout_ms);

private:
    Event(const Event&);
    Event& operator=(const Event&);
    void* impl_;
};

class AtomicBool {
public:
    explicit AtomicBool(bool value = false);
    bool load() const;
    void store(bool value);

private:
    long value_;
};

typedef void (*ThreadFunc)(void*);

class Thread {
public:
    Thread();
    ~Thread();
    bool start(ThreadFunc function, void* argument);
    void join();
    void detach();
    bool joinable() const;

private:
    Thread(const Thread&);
    Thread& operator=(const Thread&);
#if defined(_WIN32)
    static unsigned int __stdcall entry(void* argument);
#else
    static void* entry(void* argument);
#endif

    void* handle_;
    ThreadFunc function_;
    void* argument_;
    bool joinable_;
};

void start_detached_thread(ThreadFunc function, void* argument);

U64 now_us();
unsigned long now_ms();
void sleep_ms(unsigned long milliseconds);

template <typename T>
std::string toString(const T& value) {
    std::ostringstream stream;
    stream << value;
    return stream.str();
}

template <typename T>
T min_value(T left, T right) {
    return left < right ? left : right;
}

template <typename T>
T max_value(T left, T right) {
    return left > right ? left : right;
}

inline bool is_finite_value(float value) {
    return (value == value) && value <= FLT_MAX && value >= -FLT_MAX;
}

inline bool is_finite_value(double value) {
    return (value == value) && value <= DBL_MAX && value >= -DBL_MAX;
}

} // namespace mil1553

#endif
