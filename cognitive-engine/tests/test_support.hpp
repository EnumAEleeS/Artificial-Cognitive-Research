#pragma once

// Tiny dependency-free test harness. Each test file defines tests with
// ACR_TEST(name) { ... } and ends with ACR_TEST_MAIN().

#include <cmath>
#include <cstdio>
#include <exception>
#include <functional>
#include <string>
#include <vector>

namespace acr_test {

struct Case {
    const char* name;
    std::function<void()> fn;
};

inline std::vector<Case>& registry() {
    static std::vector<Case> r;
    return r;
}
inline int& failures() {
    static int f = 0;
    return f;
}

struct Registrar {
    Registrar(const char* name, std::function<void()> fn) { registry().push_back({name, std::move(fn)}); }
};

inline int run_all() {
    int failed_cases = 0;
    for (auto& c : registry()) {
        const int before = failures();
        try {
            c.fn();
        } catch (const std::exception& e) {
            std::printf("  FAIL  %s: unexpected exception: %s\n", c.name, e.what());
            ++failures();
        } catch (...) {
            std::printf("  FAIL  %s: unexpected unknown exception\n", c.name);
            ++failures();
        }
        const bool ok = failures() == before;
        std::printf("[%s] %s\n", ok ? " ok " : "FAIL", c.name);
        if (!ok) ++failed_cases;
    }
    std::printf("%zu test(s), %d failed\n", registry().size(), failed_cases);
    return failed_cases == 0 ? 0 : 1;
}

}  // namespace acr_test

#define ACR_CONCAT_(a, b) a##b
#define ACR_CONCAT(a, b) ACR_CONCAT_(a, b)

#define ACR_TEST(name)                                                              \
    static void ACR_CONCAT(acr_test_fn_, name)();                                   \
    static acr_test::Registrar ACR_CONCAT(acr_test_reg_, name)(#name,               \
                                                               ACR_CONCAT(acr_test_fn_, name)); \
    static void ACR_CONCAT(acr_test_fn_, name)()

#define ACR_CHECK(cond)                                                             \
    do {                                                                            \
        if (!(cond)) {                                                              \
            std::printf("  FAIL  %s:%d: %s\n", __FILE__, __LINE__, #cond);          \
            ++acr_test::failures();                                                 \
        }                                                                           \
    } while (0)

#define ACR_CHECK_EQ(a, b)                                                          \
    do {                                                                            \
        if (!((a) == (b))) {                                                        \
            std::printf("  FAIL  %s:%d: %s == %s\n", __FILE__, __LINE__, #a, #b);   \
            ++acr_test::failures();                                                 \
        }                                                                           \
    } while (0)

#define ACR_CHECK_NEAR(a, b, eps)                                                   \
    do {                                                                            \
        if (!(std::fabs((a) - (b)) <= (eps))) {                                     \
            std::printf("  FAIL  %s:%d: %s ~= %s\n", __FILE__, __LINE__, #a, #b);   \
            ++acr_test::failures();                                                 \
        }                                                                           \
    } while (0)

#define ACR_CHECK_THROWS(expr, ExcType)                                             \
    do {                                                                            \
        bool acr_caught = false;                                                    \
        try {                                                                       \
            (void)(expr);                                                           \
        } catch (const ExcType&) {                                                  \
            acr_caught = true;                                                      \
        } catch (...) {                                                             \
        }                                                                           \
        if (!acr_caught) {                                                          \
            std::printf("  FAIL  %s:%d: expected %s from %s\n", __FILE__, __LINE__, #ExcType, #expr); \
            ++acr_test::failures();                                                 \
        }                                                                           \
    } while (0)

#define ACR_TEST_MAIN() \
    int main() { return acr_test::run_all(); }
