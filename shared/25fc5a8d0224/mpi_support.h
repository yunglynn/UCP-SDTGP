// MPI lifecycle, eight-process checks, collective exchange and unchanged search-clock
// helpers. Publication cleanup only; executable semantics are checked against the
// frozen source.

#ifndef STANDALONE_CED_MPI_SUPPORT_H
#define STANDALONE_CED_MPI_SUPPORT_H
#include "../CED_schedule/Problems.h"
#ifdef USE_MPI
#include <mpi.h>
#endif
#include <algorithm>
#include <chrono>
#include <stdexcept>
#include <vector>
#include <iostream>
namespace standalone_ced {
class MpiSession {
public:
  MpiSession(int *argc, char ***argv) {
#ifdef USE_MPI
    MPI_Init(argc, argv);
    MPI_Comm_rank(MPI_COMM_WORLD, &rank_);
    MPI_Comm_size(MPI_COMM_WORLD, &size_);
#endif
  }
  ~MpiSession() {
#ifdef USE_MPI
    MPI_Finalize();
#endif
  }
  // Implement rank for this module; retain its input/output contract, iteration order
  // and state updates.
  int rank() const {
    return rank_;
  }
  // Implement size for this module; retain its input/output contract, iteration order
  // and state updates.
  int size() const {
    return size_;
  }

private:
  int rank_ = 0;
  int size_ = 1;
};
// Implement wall_time for this module; retain its input/output contract, iteration
// order and state updates.
inline double wall_time() {
  using Clock = std::chrono::steady_clock;
  return std::chrono::duration<double>(Clock::now().time_since_epoch()).count();
}
// Implement require_eight_processes for this module; retain its input/output contract,
// iteration order and state updates.
inline void require_eight_processes(int size) {
  if (size != 8)
    throw std::runtime_error("standalone comparison requires 8 MPI processes");
}

} // namespace standalone_ced
#endif
