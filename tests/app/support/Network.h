#pragma once
// Packets to and from 127.0.0.1.
#include <catch2/catch_test_macros.hpp>

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <thread>
#include <vector>

using Bytes = std::vector<uint8_t>;

inline sockaddr_in Local(int port) {
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = htons(port);
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    return a;
}

// Below the ports the system hands out, and starting at another one in every process and every call: tests that run at
// the same time don't take each other's port between this and its use.
inline int FreePort() {
    static int next = 10000 + getpid() % 2000 * 10;
    while (true) {
        next = next < 30000 ? next + 1 : 10000;
        const int tcp = socket(AF_INET, SOCK_STREAM, 0), udp = socket(AF_INET, SOCK_DGRAM, 0);
        const sockaddr_in a = Local(next);
        const bool ok = bind(tcp, (const sockaddr*)&a, sizeof a) == 0 && bind(udp, (const sockaddr*)&a, sizeof a) == 0;
        close(tcp);
        close(udp);
        if (ok) return next;
    }
}

inline void SendUdp(int port, const Bytes& packet) {
    const int s = socket(AF_INET, SOCK_DGRAM, 0);
    const sockaddr_in a = Local(port);
    sendto(s, packet.data(), packet.size(), 0, (const sockaddr*)&a, sizeof a);
    close(s);
}

// keeps sending one packet from a thread of its own
class Sender {
    std::atomic<bool> _stop{ false };
    std::thread _thread;

public:
    Sender(int port, const Bytes& packet) : _thread([this, port, packet] {
        while (!_stop) {
            SendUdp(port, packet);
            std::this_thread::sleep_for(std::chrono::microseconds(300));
        }
    }) {}
    ~Sender() {
        _stop = true;
        _thread.join();
    }
};

// what arrives at a port
struct Receiver {
    int s = socket(AF_INET, SOCK_DGRAM, 0);
    explicit Receiver(int port) {
        const sockaddr_in a = Local(port);
        REQUIRE(bind(s, (const sockaddr*)&a, sizeof a) == 0);
        fcntl(s, F_SETFL, O_NONBLOCK);
    }
    ~Receiver() { close(s); }
    // empty when there is none
    Bytes Next() {
        Bytes b(2000);
        const ssize_t n = recv(s, b.data(), b.size(), 0);
        b.resize(n > 0 ? n : 0);
        return b;
    }
};

inline Bytes Osc(const std::string& path, int value) {
    Bytes p(path.begin(), path.end());
    do p.push_back(0);
    while (p.size() % 4 != 0);
    for (int c : { (int)',', (int)'i', 0, 0, value >> 24, value >> 16, value >> 8, value }) p.push_back((uint8_t)c);
    return p;
}
