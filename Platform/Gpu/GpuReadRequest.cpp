#include "GpuReadRequest.h"

#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuDevice.h"

#include <cassert>

GpuReadRequest::GpuReadRequest(GpuDevice& device) : _device{device}, _host{device} {}

void GpuReadRequest::Request(const GpuBuffer& buffer, const std::size_t offset, const std::size_t bytes) {
    assert(!_serial && bytes > 0);
    _host.Reserve(bytes);
    _device.GetCommands().CopyToHost(buffer, offset, _host, bytes);
    _serial = _device.GetCurrentSerial();
    _requestedBytes = bytes;
}

bool GpuReadRequest::IsPending() const {
    return _serial.has_value();
}

bool GpuReadRequest::IsReady() const {
    return _serial && _device.IsComplete(*_serial);
}

void GpuReadRequest::_takeBytes(const std::span<std::byte> bytes) {
    assert(_serial && bytes.size() <= _requestedBytes);
    // Waits for the copy, if the GPU has not made it, and sends it first if it is still to be sent.
    _device.WaitFor(*_serial);
    _host.Read(bytes);
    _serial.reset();
}
