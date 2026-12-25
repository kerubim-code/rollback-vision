#pragma once

#include "source/source_core.h"

#include <memory>

namespace dc {

using SourceHandle = std::shared_ptr<SourceCore>;

inline SourceCore *CoreFromHandle(void *data)
{
	auto *handle = static_cast<SourceHandle *>(data);
	return (handle && *handle) ? handle->get() : nullptr;
}

}
