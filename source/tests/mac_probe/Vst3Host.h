#pragma once

#include "pluginterfaces/base/funknown.h"

#include <cstring>
#include <stdexcept>
#include <string>

namespace smoke
{
using namespace Steinberg;

inline void require(bool okay, const char* message)
{
    if (!okay)
        throw std::runtime_error(message);
}

inline bool sameId(const TUID a, const TUID b) { return std::memcmp(a, b, sizeof(TUID)) == 0; }

template<typename Interface>
class HostObject : public Interface
{
public:
    explicit HostObject(const TUID id) : type(id) {}
    tresult PLUGIN_API queryInterface(const TUID id, void** object) override
    {
        if (sameId(id, type) || sameId(id, INLINE_UID_OF(FUnknown)))
        {
            *object = static_cast<Interface*>(this);
            addRef();
            return kResultOk;
        }
        *object = nullptr;
        return kNoInterface;
    }
    uint32 PLUGIN_API addRef() override { return ++refs; }
    // The test harness holds an owning reference to each host object on the stack.
    uint32 PLUGIN_API release() override { return refs > 1 ? --refs : 1; }
private:
    const char* type;
    uint32 refs = 1;
};

template<typename Interface>
class Ref
{
public:
    explicit Ref(Interface* value = nullptr) : pointer(value) {}
    ~Ref() { if (pointer) pointer->release(); }
    Ref(const Ref&) = delete;
    Ref& operator=(const Ref&) = delete;
    Interface* operator->() const { return pointer; }
    Interface& operator*() const { return *pointer; }
    Interface* get() const { return pointer; }
    explicit operator bool() const { return pointer != nullptr; }
private:
    Interface* pointer;
};

template<typename Interface>
Ref<Interface> query(FUnknown& subject, const TUID iid)
{
    void* object = nullptr;
    subject.queryInterface(iid, &object);
    return Ref<Interface>(static_cast<Interface*>(object));
}
} // namespace smoke
