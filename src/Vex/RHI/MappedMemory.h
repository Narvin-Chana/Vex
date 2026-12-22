#pragma once

#include <Vex/Core/Containers/Span.h>
#include <Vex/Core/Types.h>
#include <Vex/Core/Utility/Concepts.h>

#include <Vex/RHI/RHIFwd.h>

namespace vex
{

class MappedMemory
{
public:
    explicit MappedMemory(const RHIBuffer& buffer);

    MappedMemory() = delete;
    MappedMemory(const MappedMemory&) = delete;
    MappedMemory& operator=(const MappedMemory&) = delete;

    MappedMemory(MappedMemory&&) = default;
    MappedMemory& operator=(MappedMemory&&) = default;
    ~MappedMemory() = default;

    void WriteData(Span<const byte> inData);
    void WriteData(Span<const byte> inData, u64 byteOffset);
    void ReadData(u64 byteOffset, Span<byte> outData);
    void ReadData(Span<byte> outData);

    template <class T>
        requires(not IsContainer<T>)
    void WriteData(const T& inData);
    template <class T>
        requires(not IsContainer<T>)
    void ReadData(T& outData);

    [[nodiscard]] Span<byte> GetMappedRange()
    {
        return mappedData;
    };

    [[nodiscard]] Span<const byte> GetMappedRange() const
    {
        return mappedData;
    };

private:
    Span<byte> mappedData;
};

template <class T>
    requires(not IsContainer<T>)
void MappedMemory::WriteData(const T& inData)
{
    const byte* dataPtr = reinterpret_cast<const byte*>(&inData);
    WriteData({ dataPtr, sizeof(T) });
}

template <class T>
    requires(not IsContainer<T>)
void MappedMemory::ReadData(T& outData)
{
    byte* dataPtr = reinterpret_cast<byte*>(&outData);
    ReadData({ dataPtr, sizeof(T) });
}

} // namespace vex