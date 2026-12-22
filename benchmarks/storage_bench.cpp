#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <string>
#include <thread>
#include <vector>

#include "minidb/storage/disk_manager.h"

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
using namespace minidb;

#ifndef BENCH_BUILD_TYPE
#define BENCH_BUILD_TYPE ""
#endif

namespace {

volatile std::uint64_t g_sink;  // keeps reads from being optimized away

double secs_since(Clock::time_point t0) {
    return std::chrono::duration<double>(Clock::now() - t0).count();
}

double median(std::vector<double> v) {
    std::sort(v.begin(), v.end());
    return v[v.size() / 2];
}

struct Run {
    double alloc_s, write_s, sync_s, seq_s, rand_s, sync_each_s;
};

Run run_once(const fs::path& path, std::uint32_t n, std::uint32_t m_sync) {
    fs::remove(path);
    Run r{};
    {
        DiskManager dm(path);

        auto t = Clock::now();
        for (std::uint32_t i = 0; i < n; ++i) dm.allocate_page();
        r.alloc_s = secs_since(t);

        Page p;
        std::memset(p.payload(), 0xAB, kPagePayloadSize);
        t = Clock::now();
        for (page_id_t id = 1; id <= n; ++id) {
            p.payload()[0] = static_cast<std::byte>(id & 0xFF);
            dm.write_page(id, p);
        }
        r.write_s = secs_since(t);

        t = Clock::now();
        dm.sync();
        r.sync_s = secs_since(t);

        Page out;
        std::uint64_t acc = 0;
        t = Clock::now();
        for (page_id_t id = 1; id <= n; ++id) {
            dm.read_page(id, out);
            acc += std::to_integer<std::uint64_t>(out.payload()[0]);
        }
        r.seq_s = secs_since(t);

        std::mt19937 rng(12345);  // fixed seed: same access pattern every run
        std::uniform_int_distribution<std::uint32_t> dist(1, n);
        t = Clock::now();
        for (std::uint32_t i = 0; i < n; ++i) {
            dm.read_page(dist(rng), out);
            acc += std::to_integer<std::uint64_t>(out.payload()[0]);
        }
        r.rand_s = secs_since(t);
        g_sink = acc;

        t = Clock::now();
        for (std::uint32_t k = 0; k < m_sync; ++k) {
            dm.write_page(1 + k % n, p);
            dm.sync();
        }
        r.sync_each_s = secs_since(t);
    }
    fs::remove(path);
    return r;
}

std::string cpu_name() {
#ifdef _WIN32
    const char* v = std::getenv("PROCESSOR_IDENTIFIER");
    return v ? v : "unknown";
#else
    std::ifstream f("/proc/cpuinfo");
    for (std::string line; std::getline(f, line);) {
        if (line.rfind("model name", 0) == 0) return line.substr(line.find(':') + 2);
    }
    return "unknown";
#endif
}

}  // namespace

int main(int argc, char** argv) {
    const std::uint32_t n = argc > 1 ? static_cast<std::uint32_t>(std::stoul(argv[1])) : 20000;
    const int runs = argc > 2 ? std::stoi(argv[2]) : 5;
    const std::uint32_t m_sync = 200;
    const fs::path path = "data/bench.db";
    fs::create_directories(path.parent_path());

    std::cout << "== MiniDB storage benchmark ==\n"
              << "CPU:        " << cpu_name() << " (" << std::thread::hardware_concurrency()
              << " threads)\n"
#ifdef _WIN32
              << "OS:         Windows\n"
#else
              << "OS:         Linux/Unix\n"
#endif
              << "Compiler:   " << __VERSION__ << "\n"
              << "Build type: " << BENCH_BUILD_TYPE << "\n"
              << "Pages:      " << n << " x " << kPageSize << " B = "
              << (static_cast<double>(n) * kPageSize / (1024 * 1024)) << " MiB, runs: " << runs
              << "\n"
              << "Bench file: " << fs::absolute(path).string() << " (note the drive)\n\n";

    std::vector<double> alloc, write, sync, seq, rnd, sync_each;
    for (int i = 0; i < runs; ++i) {
        const Run r = run_once(path, n, m_sync);
        alloc.push_back(r.alloc_s);
        write.push_back(r.write_s);
        sync.push_back(r.sync_s);
        seq.push_back(r.seq_s);
        rnd.push_back(r.rand_s);
        sync_each.push_back(r.sync_each_s);
        std::cout << "run " << (i + 1) << "/" << runs << " done\n";
    }

    auto rate = [&](double s) { return static_cast<double>(n) / s; };
    auto mibs = [&](double s) { return static_cast<double>(n) * kPageSize / (1024.0 * 1024.0) / s; };
    auto us_per = [&](double s, std::uint32_t k) { return s / k * 1e6; };

    std::cout << std::fixed << std::setprecision(1) << "\nMedian over " << runs << " runs:\n"
              << "  allocate_page (no sync)   " << rate(median(alloc)) << " pages/s, "
              << us_per(median(alloc), n) << " us/page\n"
              << "  write_page (no sync)      " << rate(median(write)) << " pages/s, "
              << mibs(median(write)) << " MiB/s\n"
              << "  sync after bulk write     " << median(sync) * 1000 << " ms\n"
              << "  sequential read (warm)    " << rate(median(seq)) << " pages/s, "
              << mibs(median(seq)) << " MiB/s\n"
              << "  random read (warm)        " << rate(median(rnd)) << " pages/s, "
              << us_per(median(rnd), n) << " us/page\n"
              << "  write + sync per page     " << us_per(median(sync_each), m_sync)
              << " us/op (" << m_sync << " ops)\n";
}