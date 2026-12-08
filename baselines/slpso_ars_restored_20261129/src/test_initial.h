// Retained SLPSO initialization, not disposable test code: generates the selected
// uniform initial vectors and records their hashes. Publication cleanup only;
// executable semantics are checked against the frozen source.

#ifndef CED_CONSOLE_INITIAL_H
#define CED_CONSOLE_INITIAL_H
#include <random>
#include <cstring>
#include <iostream>
#include <cstdlib>
#include <mpi.h>
#include <sstream>
inline long long ced_test_count = 0;
// Generate the selected initial vectors and gather their hashes; this changes solver
// initialization and must be retained.
inline void ced_test_initial(double *p, size_t n, unsigned seed, int rank) {
  std::cout.setf(std::ios::unitbuf);
  std::mt19937_64 rng(static_cast<unsigned long long>(seed) +
                      static_cast<unsigned>(rank) * 130363U);
  std::uniform_real_distribution<double> u(0., 1.);
  unsigned long long hash = 1469598103934665603ULL;
  for (size_t i = 0; i < n; ++i) {
    p[i] = u(rng);
    unsigned long long b;
    std::memcpy(&b, p + i, 8);
    hash ^= b;
    hash *= 1099511628211ULL;
  }
  unsigned long long hashes[8];
  MPI_Gather(&hash, 1, MPI_UNSIGNED_LONG_LONG, hashes, 1, MPI_UNSIGNED_LONG_LONG, 0,
             MPI_COMM_WORLD);
  if (rank == 0) {
    std::cout << "TEST_INITIAL_HASHES";
    for (auto h : hashes)
      std::cout << "," << h;
    std::cout << std::endl;
  }
}
#endif
