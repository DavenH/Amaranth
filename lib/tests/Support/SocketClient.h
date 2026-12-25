#pragma once

#include <catch2/catch_test_macros.hpp>
#include <cerrno>
#include <cstring>
#include <string>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include <JuceHeader.h>

namespace Amaranth::Tests {

struct SocketClient {
    explicit SocketClient(const juce::String& path) {
        sockaddr_un address {};
        address.sun_family = AF_UNIX;
        REQUIRE(path.getNumBytesAsUTF8() < sizeof(address.sun_path));
        std::strcpy(address.sun_path, path.toRawUTF8());

        fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
        REQUIRE(fd >= 0);
      #if JUCE_MAC
        const int enabled = 1;
        ::setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &enabled, sizeof(enabled));
      #endif
        if (::connect(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
            const std::string message = std::strerror(errno);
            ::close(fd);
            FAIL("Could not connect to session: " << message);
        }
    }

    SocketClient(const SocketClient&) = delete;
    SocketClient& operator=(const SocketClient&) = delete;

    ~SocketClient() {
        ::close(fd);
    }

    void send(const std::string& text) const {
        size_t sent = 0;
        while (sent < text.size()) {
          #if JUCE_LINUX
            const int flags = MSG_NOSIGNAL;
          #else
            const int flags = 0;
          #endif
            const auto count = ::send(fd, text.data() + sent, text.size() - sent, flags);
            REQUIRE(count > 0);
            sent += size_t(count);
        }
    }

    juce::var response(int timeoutMs = 3000) {
        const double deadline = juce::Time::getMillisecondCounterHiRes() + timeoutMs;
        while (input.find('\n') == std::string::npos
                && juce::Time::getMillisecondCounterHiRes() < deadline) {
            juce::MessageManager::getInstance()->runDispatchLoopUntil(5);
            char bytes[4096];
            const auto count = ::recv(fd, bytes, sizeof(bytes), MSG_DONTWAIT);
            if (count > 0) {
                input.append(bytes, size_t(count));
            } else if (count == 0) {
                break;
            } else {
                REQUIRE((errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR));
            }
        }
        const auto newline = input.find('\n');
        REQUIRE(newline != std::string::npos);
        const auto result = juce::JSON::parse(juce::String::fromUTF8(input.data(), int(newline)));
        input.erase(0, newline + 1);
        return result;
    }

    int fd;
    std::string input;
};

}
