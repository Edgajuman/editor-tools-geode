#include "OpenVectorEngine.hpp"

namespace picker::openvector {
namespace {
constexpr auto unavailable="OpenVector externo no está disponible en Android. Usa la ruta Raster.";
}
Engine::Engine()=default;
Engine& Engine::get() {static Engine engine;return engine;}
std::filesystem::path Engine::binary() const {return {};}
bool Engine::installing() const {return false;}
void Engine::ensureInstalled(InstallCallback callback) {if (callback) callback(false,unavailable);}
std::string Engine::vectorize(std::vector<std::uint8_t> const&,unsigned,unsigned,unsigned,unsigned,
    std::atomic_bool const&,std::string& error) const {error=unavailable;return {};}
}
