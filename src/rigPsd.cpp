#include "rigPsd.h"

#include "PixelPsdFormats.h"
#include "core/RigKitEngine.h"
#include "core/pack/PackRegistry.h"
#include "ecs/MEcs.h"

#include <spdlog/spdlog.h>

namespace rigkit {

rigPsd::rigPsd() : IPack("rigPsd") {}

bool rigPsd::init() {
	spdlog::info("[rigPsd] init (PSD IO leaf)");
	return true;
}

void rigPsd::setup() {
	auto* engine = getEngine();
	if (engine) {
		if (auto* ecs = engine->getECSManager()) {
			psd::registerPixelFormats(*ecs);
		}
	}
	spdlog::info("[rigPsd] setup (PSD format registry)");
}

} // namespace rigkit

namespace {
struct rigPsdRegistrar {
	rigPsdRegistrar() {
		rigkit::PackRegistry::instance().addFactory("rigPsd", []() {
			return std::shared_ptr<rigkit::IPack>(std::make_shared<rigkit::rigPsd>());
		});
	}
};
static rigPsdRegistrar rigPsd_auto_reg;
} // namespace
