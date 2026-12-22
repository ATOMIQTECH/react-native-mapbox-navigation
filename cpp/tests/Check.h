#pragma once

#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <utility>
#include <vector>

struct TestCase {
  std::string name;
  std::function<void()> body;
};

inline std::vector<TestCase>& testCases() {
  static std::vector<TestCase> cases;
  return cases;
}

inline int& failureCount() {
  static int count = 0;
  return count;
}

struct Register {
  Register(std::string name, std::function<void()> body) {
    testCases().push_back({std::move(name), std::move(body)});
  }
};

#define JOIN_INNER(a, b) a##b
#define JOIN(a, b) JOIN_INNER(a, b)
#define TEST(name) \
  static void JOIN(test_, __LINE__)(); \
  static Register JOIN(register_, __LINE__)(name, JOIN(test_, __LINE__)); \
  static void JOIN(test_, __LINE__)()

#define EXPECT_BELOW(actual, limit) \
  do { \
    const double value = (actual); \
    const double bound = (limit); \
    if (!(value < bound)) { \
      ++failureCount(); \
      std::printf("  FAIL %s:%d  %s = %.4f, expected < %.4f\n", __FILE__, __LINE__, #actual, value, bound); \
    } \
  } while (false)

#define EXPECT_NEAR(actual, expected, tolerance) \
  EXPECT_BELOW(std::abs((actual) - (expected)), tolerance)

#define EXPECT_TRUE(condition) \
  do { \
    if (!(condition)) { \
      ++failureCount(); \
      std::printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #condition); \
    } \
  } while (false)
