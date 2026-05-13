#include "Controller.hpp"
#include "Spline.hpp"

#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include <array>
#include <atomic>
#include <chrono>
#include <cctype>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>

static bool parseField(const std::string& msg, const std::string& key, double& out) {
    const auto keyPos = msg.find("\"" + key + "\"");
    if (keyPos == std::string::npos) return false;

    auto colonPos = msg.find(':', keyPos);
    if (colonPos == std::string::npos) return false;
    ++colonPos;

    while (colonPos < msg.size() && std::isspace(static_cast<unsigned char>(msg[colonPos]))) {
        ++colonPos;
    }

    size_t endPos = colonPos;
    while (endPos < msg.size()) {
        char c = msg[endPos];
        if (std::isdigit(static_cast<unsigned char>(c)) ||
            c == '.' || c == '-' || c == '+' || c == 'e' || c == 'E') {
            ++endPos;
        } else {
            break;
        }
    }

    try {
        out = std::stod(msg.substr(colonPos, endPos - colonPos));
        return true;
    } catch (...) {
        return false;
    }
}

static bool parseWaypoint(const std::string& msg, Waypoint& wp) {
    return parseField(msg, "t", wp.t) &&
           parseField(msg, "p", wp.p) &&
           parseField(msg, "v", wp.v) &&
           parseField(msg, "a", wp.a);
}

static int createUnixServerSocket(const std::string& path) {
    int fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) {
        throw std::runtime_error("socket() failed");
    }

    ::unlink(path.c_str());

    sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    std::strncpy(addr.sun_path, path.c_str(), sizeof(addr.sun_path) - 1);

    if (::bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        ::close(fd);
        throw std::runtime_error("bind() failed");
    }

    if (::listen(fd, 1) < 0) {
        ::close(fd);
        throw std::runtime_error("listen() failed");
    }

    return fd;
}

int main() {
    using clock = std::chrono::steady_clock;
    using namespace std::chrono_literals;

    std::cout << std::fixed << std::setprecision(3);

    constexpr auto loopPeriod = 1ms;
    const std::string socketPath = "/tmp/neuro_sync.sock";

    TrajectoryBuffer buffer;
    std::atomic<bool> running{true};

    State currentState{0.0, 0.0, 0.0};

    std::thread networkThread([&]() {
        int serverFd = -1;
        int clientFd = -1;

        try {
            serverFd = createUnixServerSocket(socketPath);
            std::cout << "[producer] listening on " << socketPath << '\n';

            clientFd = ::accept(serverFd, nullptr, nullptr);
            if (clientFd < 0) {
                throw std::runtime_error("accept() failed");
            }

            std::cout << "[producer] client connected\n";

            std::array<char, 1024> recvBuf{};
            std::string partial;

            while (running.load()) {
                ssize_t n = ::read(clientFd, recvBuf.data(), recvBuf.size());
                if (n <= 0) {
                    std::cout << "[producer] client disconnected\n";
                    break;
                }

                partial.append(recvBuf.data(), static_cast<size_t>(n));

                size_t newlinePos;
                while ((newlinePos = partial.find('\n')) != std::string::npos) {
                    std::string line = partial.substr(0, newlinePos);
                    partial.erase(0, newlinePos + 1);

                    if (line.empty()) continue;

                    Waypoint wp{};
                    if (parseWaypoint(line, wp)) {
                        buffer.push(wp);
                        std::cout << "[producer] received waypoint: "
                                  << "t=" << wp.t
                                  << ", p=" << wp.p
                                  << ", v=" << wp.v
                                  << ", a=" << wp.a << '\n';
                    } else {
                        std::cerr << "[producer] parse failed: " << line << '\n';
                    }
                }
            }
        } catch (const std::exception& e) {
            std::cerr << "[producer] error: " << e.what() << '\n';
        }

        running.store(false);
        buffer.notifyShutdown();

        if (clientFd >= 0) ::close(clientFd);
        if (serverFd >= 0) ::close(serverFd);
        ::unlink(socketPath.c_str());
    });

    std::thread realtimeThread([&]() {
        QuinticSpline spline;
        bool haveActiveSpline = false;
        auto segmentStart = clock::now();
        auto lastPrint = clock::now();

        while (running.load()) {
            auto tickStart = clock::now();

            if (auto nextWp = buffer.tryPop()) {
                State start = currentState;
                State end{nextWp->p, nextWp->v, nextWp->a};

                try {
                    spline.solve(nextWp->t, start, end);
                    segmentStart = tickStart;
                    haveActiveSpline = true;

                    std::cout << "[rt] new spline started: "
                              << "duration=" << nextWp->t
                              << "s, target(p=" << nextWp->p
                              << ", v=" << nextWp->v
                              << ", a=" << nextWp->a << ")\n";
                } catch (const std::exception& e) {
                    std::cerr << "[rt] spline solve failed: " << e.what() << '\n';
                }
            }

            if (haveActiveSpline) {
                const double elapsed =
                    std::chrono::duration<double>(tickStart - segmentStart).count();

                currentState = spline.getPoint(elapsed);

                if (tickStart - lastPrint >= std::chrono::milliseconds(50)) {
                    std::cout << "[rt] state: "
                              << "p=" << currentState.p
                              << ", v=" << currentState.v
                              << ", a=" << currentState.a
                              << ", t=" << elapsed << "s\n";
                    lastPrint = tickStart;
                }

                if (elapsed >= spline.duration()) {
                    haveActiveSpline = false;
                    std::cout << "[rt] spline complete at "
                              << "p=" << currentState.p
                              << ", v=" << currentState.v
                              << ", a=" << currentState.a << '\n';
                }
            }

            std::this_thread::sleep_until(tickStart + loopPeriod);
        }

        std::cout << "[rt] realtime loop stopped\n";
    });

    std::cout << "Neuro-Sync running. Press Enter to stop.\n";
    std::cin.get();

    running.store(false);
    buffer.notifyShutdown();

    if (networkThread.joinable()) networkThread.join();
    if (realtimeThread.joinable()) realtimeThread.join();

    std::cout << "[main] shutdown complete\n";
    return 0;
}