// Map each supported task scale to its original resource counts and input path; retain
// deterministic seed handling. Publication cleanup only; executable semantics are
// checked against the frozen source.

#ifndef STANDALONE_CED_BENCHMARK_CONFIG_H
#define STANDALONE_CED_BENCHMARK_CONFIG_H
#ifndef TNUM
#define TNUM 1000
#endif
#ifndef MAXGEN
#define MAXGEN 50
#endif
#ifndef MOPT_NUM
#define MOPT_NUM 5
#endif
#include <cstdlib>
namespace standalone_ced {
inline constexpr int kPopulationSize = 8;
// Implement experiment_seed for this module; retain its input/output contract,
// iteration order and state updates.
inline unsigned experiment_seed() {
  const char *value = std::getenv("CED_SEED");
  return value == nullptr ? 20260616U
                          : static_cast<unsigned>(std::strtoul(value, nullptr, 10));
}
#ifndef STANDALONE_POWER_FILE_PATH
#define STANDALONE_POWER_FILE_PATH "data/Power_Consumption.txt"
#endif
inline constexpr const char *kPowerPath = STANDALONE_POWER_FILE_PATH;
#if TNUM >= 1000000
inline constexpr int kCloudCount = 16000;
inline constexpr int kEdgeCount = 4000;
inline constexpr int kDeviceCount = 64000;
#ifndef STANDALONE_DATA_FILE_PATH
#define STANDALONE_DATA_FILE_PATH "data/datamatrix_1000000_compact"
#endif
#elif TNUM >= 100000
inline constexpr int kCloudCount = 1600;
inline constexpr int kEdgeCount = 400;
inline constexpr int kDeviceCount = 6400;
#ifndef STANDALONE_DATA_FILE_PATH
#define STANDALONE_DATA_FILE_PATH "data/datamatrix_100000"
#endif
#elif TNUM >= 10000
inline constexpr int kCloudCount = 160;
inline constexpr int kEdgeCount = 40;
inline constexpr int kDeviceCount = 640;
#ifndef STANDALONE_DATA_FILE_PATH
#define STANDALONE_DATA_FILE_PATH "data/datamatrix_10000"
#endif
#else
inline constexpr int kCloudCount = 16;
inline constexpr int kEdgeCount = 4;
inline constexpr int kDeviceCount = 64;
#ifndef STANDALONE_DATA_FILE_PATH
#define STANDALONE_DATA_FILE_PATH "data/datamatrix_1000"
#endif
#endif
inline constexpr const char *kDataPath = STANDALONE_DATA_FILE_PATH;
} // namespace standalone_ced
#endif
