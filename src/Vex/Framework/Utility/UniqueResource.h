#pragma once

#include <concepts>
#include <utility>

#include <Vex/Framework/CommandContext.h>
#include <Vex/Framework/ResourceHandles.h>

namespace vex
{

template <class T>
concept VexResource = std::same_as<T, AccelerationStructure> or std::same_as<T, Buffer> or std::same_as<T, Texture>;

namespace UniqueResource_Internal
{

void Destroy(const AccelerationStructure& accelerationStructure);
void Destroy(const Buffer& buffer);
void Destroy(const Texture& texture);

} // namespace UniqueResource_Internal

// Destroys the resource it owns when going out of scope, must not outlive Graphics.
template <VexResource T>
class UniqueResource
{
public:
    UniqueResource() = default;
    explicit UniqueResource(T resource)
        : resource(resource)
    {
    }
    UniqueResource(UniqueResource&& other)
        : resource(std::exchange(other.resource, {}))
    {
    }
    UniqueResource& operator=(UniqueResource&& other)
    {
        if (this != &other)
        {
            Reset();
            resource = std::exchange(other.resource, {});
        }
        return *this;
    }
    UniqueResource(const UniqueResource&) = delete;
    UniqueResource& operator=(const UniqueResource&) = delete;
    ~UniqueResource()
    {
        Reset();
    }

    void Reset()
    {
        if (IsValid())
        {
            UniqueResource_Internal::Destroy(resource);
        }
        resource = T{};
    }

    void Reset(CommandContext& commandContext)
    {
        if (IsValid())
        {
            commandContext.DestroyResourceAfterExecution(resource);
        }
        resource = T{};
    }

    [[nodiscard]] const T& Get() const
    {
        return resource;
    }
    const T* operator->() const
    {
        return &resource;
    }

    [[nodiscard]] bool IsValid() const
    {
        return resource.handle.IsValid();
    }

private:
    T resource{};
};

using UniqueAccelerationStructure = UniqueResource<AccelerationStructure>;
using UniqueBuffer = UniqueResource<Buffer>;
using UniqueTexture = UniqueResource<Texture>;

} // namespace vex