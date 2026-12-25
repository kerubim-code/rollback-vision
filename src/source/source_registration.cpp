#include "core/common.h"
#include "source/source_registration.h"
#include "source/source_handle.h"
#include "source/source_properties.h"

namespace {

using dc::CoreFromHandle;
using dc::SourceCore;
using dc::SourceHandle;

const char *SourceGetName(void *)
{
	return dc::Text("Source.Name");
}

void *SourceCreate(obs_data_t *settings, obs_source_t *source)
{
	const char *name = obs_source_get_name(source);
	auto core = std::make_shared<SourceCore>(source, name ? name : "Rollback Vision",
						 static_cast<uint64_t>(reinterpret_cast<uintptr_t>(source)));
	core->Start(settings);
	return new SourceHandle(core);
}

void SourceDestroy(void *data)
{
	auto *handle = static_cast<SourceHandle *>(data);
	if (!handle)
		return;
	if (*handle)
		(*handle)->Shutdown();
	delete handle;
}

uint32_t SourceGetWidth(void *data)
{
	SourceCore *core = CoreFromHandle(data);
	return core ? core->Width() : 0;
}

uint32_t SourceGetHeight(void *data)
{
	SourceCore *core = CoreFromHandle(data);
	return core ? core->Height() : 0;
}

void SourceUpdate(void *data, obs_data_t *settings)
{
	if (SourceCore *core = CoreFromHandle(data))
		core->Update(settings);
}

void SourceGetDefaults(obs_data_t *settings)
{
	dc::ApplySourceDefaults(settings);
}

obs_properties_t *SourceGetProperties(void *data)
{
	return dc::CreateSourceProperties(data);
}

}

namespace dc {

void RegisterRollbackVisionSource()
{
	obs_source_info info{};
	info.id = "obs_rollback_vision";
	info.type = OBS_SOURCE_TYPE_INPUT;
	info.output_flags = OBS_SOURCE_ASYNC_VIDEO;
	info.get_name = SourceGetName;
	info.create = SourceCreate;
	info.destroy = SourceDestroy;
	info.get_width = SourceGetWidth;
	info.get_height = SourceGetHeight;
	info.get_defaults = SourceGetDefaults;
	info.get_properties = SourceGetProperties;
	info.update = SourceUpdate;

	obs_register_source_s(&info, sizeof(info));
}

}
