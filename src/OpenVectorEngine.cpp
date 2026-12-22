#include "OpenVectorEngine.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>
#include <wincodec.h>

#include <Geode/Geode.hpp>
#include <Geode/utils/web.hpp>
#include <Geode/utils/async.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <climits>
#include <cstring>
#include <fstream>
#include <iterator>
#include <memory>
#include <sstream>
#include <thread>
#include <utility>

namespace picker::openvector {
using namespace geode::prelude;
namespace {
constexpr char url[] = "https://registry.npmjs.org/openvector/-/openvector-0.1.6.tgz";
constexpr char integrity[] = "i41Yz1/MDxBEsIXb713oku4Em0t/5I8yBPvisnw2w2/Hr3xG9+hM5KtDUnBPVJBsDNOGnAu0vr12n70RL3waOg==";
constexpr char entry[] = "package/native/win32-x64/openvector.exe";

template<class T> struct Com {
    T* value = nullptr;
    ~Com() { if (value) value->Release(); }
    T** put() { return &value; }
    T* operator->() const { return value; }
};

std::string sha512(std::vector<std::uint8_t> const& data) {
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA512_ALGORITHM, nullptr, 0) < 0) return {};
    DWORD objectSize = 0, resultSize = 0;
    BCryptGetProperty(alg, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR>(&objectSize), sizeof(objectSize), &resultSize, 0);
    std::vector<UCHAR> object(objectSize);
    std::array<UCHAR, 64> digest{};
    bool ok = BCryptCreateHash(alg, &hash, object.data(), objectSize, nullptr, 0, 0) >= 0 &&
        data.size() <= ULONG_MAX && BCryptHashData(hash, const_cast<PUCHAR>(data.data()), static_cast<ULONG>(data.size()), 0) >= 0 &&
        BCryptFinishHash(hash, digest.data(), static_cast<ULONG>(digest.size()), 0) >= 0;
    if (hash) BCryptDestroyHash(hash);
    BCryptCloseAlgorithmProvider(alg, 0);
    if (!ok) return {};
    constexpr char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(88);
    for (std::size_t i = 0; i < digest.size(); i += 3) {
        unsigned n = unsigned(digest[i]) << 16;
        if (i + 1 < digest.size()) n |= unsigned(digest[i + 1]) << 8;
        if (i + 2 < digest.size()) n |= digest[i + 2];
        out.push_back(alphabet[(n >> 18) & 63]);
        out.push_back(alphabet[(n >> 12) & 63]);
        out.push_back(i + 1 < digest.size() ? alphabet[(n >> 6) & 63] : '=');
        out.push_back(i + 2 < digest.size() ? alphabet[n & 63] : '=');
    }
    return out;
}

std::wstring quote(std::wstring const& arg) {
    std::wstring out = L"\"";
    std::size_t slashes = 0;
    for (wchar_t c : arg) {
        if (c == L'\\') { ++slashes; continue; }
        if (c == L'\"') { out.append(slashes * 2 + 1, L'\\'); out.push_back(c); slashes = 0; continue; }
        out.append(slashes, L'\\'); slashes = 0; out.push_back(c);
    }
    out.append(slashes * 2, L'\\'); out.push_back(L'\"');
    return out;
}

int runProcess(std::filesystem::path const& exe, std::vector<std::wstring> const& args,
    std::chrono::seconds timeout, std::atomic_bool const* cancelled = nullptr) {
    SECURITY_ATTRIBUTES sa{}; sa.nLength = sizeof(sa); sa.bInheritHandle = TRUE;
    HANDLE readPipe = nullptr, writePipe = nullptr;
    if (!CreatePipe(&readPipe, &writePipe, &sa, 0)) return -1;
    SetHandleInformation(readPipe, HANDLE_FLAG_INHERIT, 0);
    std::wstring cmd = quote(exe.wstring());
    for (auto const& arg : args) { cmd.push_back(L' '); cmd += quote(arg); }
    STARTUPINFOW startup{}; startup.cb = sizeof(startup); startup.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    startup.wShowWindow = SW_HIDE; startup.hStdOutput = writePipe; startup.hStdError = writePipe;
    startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process)) {
        CloseHandle(readPipe); CloseHandle(writePipe); return -1;
    }
    CloseHandle(writePipe);
    auto start = std::chrono::steady_clock::now();
    bool aborted = false, expired = false;
    std::array<char, 1024> scratch{};
    for (;;) {
        DWORD avail = 0, read = 0;
        if (!PeekNamedPipe(readPipe, nullptr, 0, nullptr, &avail, nullptr)) break;
        if (avail) ReadFile(readPipe, scratch.data(), std::min<DWORD>(avail, DWORD(scratch.size())), &read, nullptr);
        DWORD state = WaitForSingleObject(process.hProcess, 20);
        if (state == WAIT_OBJECT_0) break;
        if (cancelled && cancelled->load(std::memory_order_relaxed)) { aborted = true; break; }
        if (std::chrono::steady_clock::now() - start > timeout) { expired = true; break; }
    }
    if (aborted || expired) TerminateProcess(process.hProcess, 1);
    WaitForSingleObject(process.hProcess, 2000);
    DWORD code = 1; GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(readPipe); CloseHandle(process.hThread); CloseHandle(process.hProcess);
    return aborted ? -3 : expired ? -2 : static_cast<int>(code);
}

bool writePng(std::vector<std::uint8_t> const& source, unsigned w, unsigned h, std::filesystem::path const& path) {
    if (!w || !h || w > 4096 || h > 4096 || source.size() != std::size_t(w) * h * 4) return false;
    auto pixels = source;
    auto rowSize=std::size_t(w)*4;
    for (unsigned y=0;y<h/2;++y) {
        auto a=pixels.begin()+std::size_t(y)*rowSize;
        auto b=pixels.begin()+std::size_t(h-y-1)*rowSize;
        std::swap_ranges(a,a+rowSize,b);
    }
    for (std::size_t i = 0; i < pixels.size(); i += 4) {
        auto a = pixels[i + 3];
        if (!a) { pixels[i] = pixels[i + 1] = pixels[i + 2] = 0; continue; }
        for (unsigned c = 0; c < 3; ++c) pixels[i + c] = static_cast<std::uint8_t>(std::min(255u, (unsigned(pixels[i + c]) * 255u + a / 2u) / a));
        std::swap(pixels[i],pixels[i+2]);
    }
    Com<IWICImagingFactory> factory;
    Com<IWICBitmap> bitmap;
    Com<IWICStream> stream;
    Com<IWICBitmapEncoder> encoder;
    Com<IWICBitmapFrameEncode> frame;
    Com<IPropertyBag2> props;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
        __uuidof(IWICImagingFactory), reinterpret_cast<void**>(factory.put()))) ||
        FAILED(factory->CreateBitmapFromMemory(w, h, GUID_WICPixelFormat32bppBGRA, w * 4,
            static_cast<UINT>(pixels.size()), pixels.data(), bitmap.put())) ||
        FAILED(factory->CreateStream(stream.put())) ||
        FAILED(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE)) ||
        FAILED(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, encoder.put())) ||
        FAILED(encoder->Initialize(stream.value, WICBitmapEncoderNoCache)) ||
        FAILED(encoder->CreateNewFrame(frame.put(), props.put())) ||
        FAILED(frame->Initialize(props.value)) || FAILED(frame->SetSize(w, h))) return false;
    WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
    if (FAILED(frame->SetPixelFormat(&format)) || !IsEqualGUID(format, GUID_WICPixelFormat32bppBGRA) ||
        FAILED(frame->WriteSource(bitmap.value, nullptr)) || FAILED(frame->Commit()) || FAILED(encoder->Commit())) return false;
    return true;
}

std::string readSvg(std::filesystem::path const& path) {
    std::error_code ec;
    auto size = std::filesystem::file_size(path, ec);
    if (ec || !size || size > 64u * 1024u * 1024u) return {};
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), {});
}
}

Engine::Engine() : m_saveRoot(Mod::get()->getSaveDir().native()) {}
Engine& Engine::get() { static Engine engine; return engine; }
std::filesystem::path Engine::binary() const {
    auto path = m_saveRoot / "openvector" / "openvector.exe";
    std::error_code ec;
    return std::filesystem::is_regular_file(path, ec) && !ec ? path : std::filesystem::path{};
}
bool Engine::installing() const { return m_installing.load(std::memory_order_acquire); }

void Engine::ensureInstalled(InstallCallback callback) {
    if (auto path = binary(); !path.empty()) { if (callback) callback(true, path.string()); return; }
    bool expected = false;
    if (!m_installing.compare_exchange_strong(expected, true)) { if (callback) callback(false, "La descarga del motor ya esta en curso."); return; }
    auto request = geode::utils::web::WebRequest().timeout(asp::Duration::fromSecs(240)).userAgent("Editor-Tools-OpenVector/1.0");
    geode::async::spawn(request.get(url), [this, callback = std::move(callback)](geode::utils::web::WebResponse response) mutable {
        if (!response.ok()) {
            m_installing.store(false, std::memory_order_release);
            auto message=fmt::format("No se pudo descargar OpenVector (HTTP {}).", response.code());
            Loader::get()->queueInMainThread([callback=std::move(callback),message=std::move(message)]() mutable {
                if (callback) callback(false,std::move(message));
            });
            return;
        }
        auto responseData = response.data();
        std::vector<std::uint8_t> bytes(responseData.begin(), responseData.end());
        std::lock_guard lock(m_mutex);
        if (m_worker.joinable()) m_worker.join();
        m_worker = std::jthread([this, bytes = std::move(bytes), callback = std::move(callback)](std::stop_token) mutable {
            std::string message;
            auto root = m_saveRoot / "openvector";
            if (bytes.size() < 5'000'000 || bytes.size() > 100'000'000) message = "El paquete OpenVector tiene un tamano inesperado.";
            else if (sha512(bytes) != integrity) message = "La verificacion SHA-512 del paquete OpenVector fallo.";
            else {
                std::error_code ec;
                auto temp = root / "install-temp";
                std::filesystem::remove_all(temp, ec); ec.clear();
                std::filesystem::create_directories(temp, ec);
                if (ec) message = "No se pudo preparar la instalacion de OpenVector.";
                else {
                    auto archive = temp / "openvector-0.1.6.tgz";
                    std::ofstream out(archive, std::ios::binary);
                    if (!out || !out.write(reinterpret_cast<char const*>(bytes.data()), std::streamsize(bytes.size()))) message = "No se pudo guardar el paquete temporal.";
                    out.close();
                    if (message.empty()) {
                        std::array<wchar_t, MAX_PATH> system{};
                        auto n = GetSystemDirectoryW(system.data(), MAX_PATH);
                        auto tar = n && n < MAX_PATH ? std::filesystem::path(system.data()) / "tar.exe" : std::filesystem::path{};
                        auto code = tar.empty() || !std::filesystem::is_regular_file(tar) ? -1 : runProcess(tar,
                            {L"-xzf", archive.wstring(), L"-C", temp.wstring(), std::wstring(entry, entry + std::strlen(entry))},
                            std::chrono::seconds(30));
                        auto extracted = temp / "package" / "native" / "win32-x64" / "openvector.exe";
                        if (code != 0 || !std::filesystem::is_regular_file(extracted)) message = "Windows no pudo extraer el binario OpenVector.";
                        else {
                            auto staged = root / "openvector.exe.tmp";
                            std::filesystem::copy_file(extracted, staged, std::filesystem::copy_options::overwrite_existing, ec);
                            if (!ec) {
                                std::filesystem::rename(staged, root / "openvector.exe", ec);
                                if (ec) { ec.clear(); std::filesystem::remove(root / "openvector.exe", ec); ec.clear(); std::filesystem::rename(staged, root / "openvector.exe", ec); }
                            }
                            if (ec) message = "No se pudo instalar el ejecutable OpenVector.";
                        }
                    }
                    std::filesystem::remove_all(temp, ec);
                }
            }
            auto ok = message.empty();
            auto path = ok ? binary().string() : message;
            m_installing.store(false, std::memory_order_release);
            Loader::get()->queueInMainThread([callback = std::move(callback), ok, path = std::move(path)]() mutable {
                if (callback) callback(ok, std::move(path));
            });
        });
    });
}

std::string Engine::vectorize(std::vector<std::uint8_t> const& rgba, unsigned width, unsigned height,
    unsigned quality, unsigned colors, std::atomic_bool const& cancelled, std::string& error) const {
    auto exe = binary();
    if (exe.empty()) { error = "Instala el motor SVG antes de convertir."; return {}; }
    if (!width || !height || rgba.size() != std::size_t(width) * height * 4 || width > 4096 || height > 4096) {
        error = "La imagen no tiene dimensiones compatibles con OpenVector."; return {};
    }
    static std::atomic_uint64_t sequence{0};
    auto root = m_saveRoot / "openvector" / "jobs";
    auto id = std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "-" + std::to_string(sequence.fetch_add(1));
    auto job = root / id;
    struct Cleanup { std::filesystem::path p; ~Cleanup() { std::error_code ec; std::filesystem::remove_all(p, ec); } } cleanup{job};
    std::error_code ec;
    std::filesystem::create_directories(job, ec);
    if (ec) { error = "No se pudo preparar la carpeta temporal de vectorizacion."; return {}; }
    auto input = job / "input.png", profile = job / "recent.json", output = job / "output.svg";
    auto com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(com) && com != RPC_E_CHANGED_MODE) { error = "No se pudo inicializar Windows Imaging Component."; return {}; }
    struct Uninit { HRESULT hr; ~Uninit() { if (SUCCEEDED(hr)) CoUninitialize(); } } uninit{com};
    if (!writePng(rgba, width, height, input)) { error = "No se pudo preparar la imagen PNG temporal."; return {}; }
    quality = std::min(quality, 2u);
    std::ofstream recent(profile, std::ios::binary);
    colors=std::clamp(colors,8u,128u);
    recent << "{\"recentBasicSettings\":[{\"basicColorCount\":" << colors << ",\"colorCount\":" << colors << ",\"paletteColorCount\":" << colors << ",\"recommendedBackgroundMode\":-1,\"settings\":{\"advanced\":false,\"antiAlias\":true,\"artifactRejection\":0,\"background\":[0,0,0,0],\"backgroundMode\":-1,\"category\":0,\"clusterColors\":true,\"complexity\":5,\"curveComplexity\":6,\"detectCorners\":true,\"minimumPixels\":0,\"palette\":[],\"paletteMode\":2,\"quality\":" << quality << ",\"sensitivity\":1,\"smoothingAntiAlias\":true,\"smoothness\":6}}]}";
    recent.close();
    if (!recent) { error = "No se pudo crear el perfil de calidad SVG."; return {}; }
    std::vector<std::wstring> args{L"vectorize", input.wstring(), L"--shrink-source", L"--layout", L"stacked",
        L"--recent-file", profile.wstring(), L"--recent-index", L"0", L"-o", output.wstring(), L"-f"};
    auto code = runProcess(exe, args, std::chrono::seconds(90), &cancelled);
    if (code == -3) { error = "Vectorizacion cancelada."; return {}; }
    if (code == -2) { error = "OpenVector supero el limite de 90 segundos."; return {}; }
    if (code != 0) { error = fmt::format("OpenVector fallo al trazar la imagen (codigo {}).", code); return {}; }
    auto svg = readSvg(output);
    if (svg.empty()) { error = "OpenVector no produjo un SVG valido."; return {}; }
    error.clear(); return svg;
}
}
