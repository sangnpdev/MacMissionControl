#include "app/update_checker.h"

#include <winhttp.h>

#include <string>

#include "config/json.h"
#include "ui/control_center_layout.h"

namespace mc {

namespace {

constexpr std::size_t kMaxResponseBytes = 64 * 1024;
constexpr const wchar_t* kDefaultReleaseUrl = L"https://github.com/sangnpdev/VeloraLumina/releases/latest";

}  // namespace

UpdateResult UpdateChecker::snapshot() const {
    std::lock_guard l(mutex_);
    return result_;
}

void UpdateChecker::cancelAndJoin() {
    if (worker_.joinable()) worker_.join();
}

void UpdateChecker::checkAsync(HWND notify) {
    if (busy_.exchange(true)) return;
    if (worker_.joinable()) worker_.join();
    {
        std::lock_guard l(mutex_);
        result_ = {UpdateResult::State::Checking, {}, {}, {}};
    }

    worker_ = std::thread([this, notify] {
        UpdateResult res;
        res.state = UpdateResult::State::Error;
        res.releaseUrl = "https://github.com/sangnpdev/VeloraLumina/releases/latest";

        HINTERNET hSession = WinHttpOpen(L"VeloraLumina/" L"0.9.6", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                         WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        HINTERNET hConnect = nullptr;
        HINTERNET hRequest = nullptr;
        if (hSession) {
            WinHttpSetTimeouts(hSession, 5000, 5000, 5000, 5000);
            hConnect = WinHttpConnect(hSession, L"api.github.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
        }
        if (hConnect) {
            hRequest = WinHttpOpenRequest(hConnect, L"GET", L"/repos/sangnpdev/VeloraLumina/releases/latest",
                                          nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
        }
        if (hRequest) {
            WinHttpAddRequestHeaders(hRequest, L"Accept: application/vnd.github+json\r\n", DWORD(-1), WINHTTP_ADDREQ_FLAG_ADD);
            if (WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
                WinHttpReceiveResponse(hRequest, nullptr)) {
                DWORD status = 0, sz = sizeof status;
                WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                    WINHTTP_HEADER_NAME_BY_INDEX, &status, &sz, WINHTTP_NO_HEADER_INDEX);
                if (status == 200) {
                    std::string body;
                    DWORD avail = 0;
                    while (WinHttpQueryDataAvailable(hRequest, &avail) && avail > 0 && body.size() < kMaxResponseBytes) {
                        const DWORD chunk = std::min<DWORD>(avail, DWORD(kMaxResponseBytes - body.size()));
                        const std::size_t off = body.size();
                        body.resize(off + chunk);
                        DWORD read = 0;
                        if (!WinHttpReadData(hRequest, body.data() + off, chunk, &read) || read == 0) {
                            body.resize(off);
                            break;
                        }
                        body.resize(off + read);
                    }
                    const auto parsed = json::parse(body);
                    if (parsed.value && parsed.value->type == json::Value::Type::Object) {
                        if (const auto* tag = parsed.value->find("tag_name"); tag && tag->type == json::Value::Type::String) {
                            res.latestTag = tag->string;
                            if (const auto* html = parsed.value->find("html_url"); html && html->type == json::Value::Type::String)
                                res.releaseUrl = html->string;
                            res.state = ui::isNewerVersion(MC_VERSION, res.latestTag)
                                            ? UpdateResult::State::UpdateAvailable
                                            : UpdateResult::State::UpToDate;
                        } else {
                            res.error = "Invalid release response";
                        }
                    } else {
                        res.error = "Failed to parse release JSON";
                    }
                } else {
                    res.error = "GitHub HTTP " + std::to_string(status);
                }
            } else {
                res.error = "Network unavailable";
            }
        } else {
            res.error = "Unable to open HTTPS connection";
        }

        if (hRequest) WinHttpCloseHandle(hRequest);
        if (hConnect) WinHttpCloseHandle(hConnect);
        if (hSession) WinHttpCloseHandle(hSession);

        {
            std::lock_guard l(mutex_);
            result_ = res;
        }
        busy_.store(false);
        if (notify && IsWindow(notify)) PostMessageW(notify, kMsgUpdateChecked, 0, 0);
        (void)kDefaultReleaseUrl;
    });
}

}  // namespace mc
