// Problem wrapper interface: dimensions, task/resource features, evaluator state and
// the exact-evaluation ledger. Publication cleanup only; executable semantics are
// checked against the frozen source.

#ifndef STANDALONE_CED_PROBLEM_H
#define STANDALONE_CED_PROBLEM_H
#include <cmath>
#include "../CED_schedule/Problems.h"
#include <map>
#include <string>
#include <vector>
namespace standalone_ced {
class CedProblem {
public:
  CedProblem(int cloud_count, int edge_count, int device_count, int task_count,
             int operations_per_job, const std::string &data_path,
             const std::string &power_path);
  ~CedProblem();
  CedProblem(const CedProblem &) = delete;
  CedProblem &operator=(const CedProblem &) = delete;
  // Implement dimension for this module; retain its input/output contract, iteration
  // order and state updates.
  int dimension() const {
    return 2 * task_count_ + 2 * operation_count_;
  }
  // Implement device_at for this module; retain its input/output contract, iteration
  // order and state updates.
  int device_at(int op, int pos) const {
    return eligible_devices_[op][pos];
  }
  // Implement edge_at for this module; retain its input/output contract, iteration
  // order and state updates.
  int edge_at(int job, int pos) const {
    return tasks_[job].AvailEdgeServerList[pos];
  }
  // Implement transport for this module; retain its input/output contract, iteration
  // order and state updates.
  double transport(int a, int b) const {
    if (a < 0)
      return 0.;
    auto q = device_device_rows_.empty()
                 ? encode_distance(std::hypot(device_x_[a] - device_x_[b],
                                              device_y_[a] - device_y_[b]))
                 : device_device_rows_[a][b];
    return DecodeDistance(q) / (100000. / 3600.);
  }
  // Implement end_of for this module; retain its input/output contract, iteration order
  // and state updates.
  double end_of(int op) const {
    return end_storage_[op / operations_per_job_][op % operations_per_job_];
  }
  // Implement task_count for this module; retain its input/output contract, iteration
  // order and state updates.
  int task_count() const {
    return task_count_;
  }
  // Implement operation_count for this module; retain its input/output contract,
  // iteration order and state updates.
  int operation_count() const {
    return operation_count_;
  }
  // Implement operations_per_job for this module; retain its input/output contract,
  // iteration order and state updates.
  int operations_per_job() const {
    return operations_per_job_;
  }
  // Implement task_computation for this module; retain its input/output contract,
  // iteration order and state updates.
  double task_computation(int task) const {
    return tasks_[task].Computation;
  }
  // Implement task_communication for this module; retain its input/output contract,
  // iteration order and state updates.
  double task_communication(int task) const {
    return tasks_[task].Communication;
  }
  // Implement task_relation_count for this module; retain its input/output contract,
  // iteration order and state updates.
  int task_relation_count(int task) const {
    return static_cast<int>(
        tasks_[task].Precedence.size() + tasks_[task].Interact.size() +
        tasks_[task].Start_Pre.size() + tasks_[task].End_Pre.size());
  }
  // Implement task_edge_choice_count for this module; retain its input/output contract,
  // iteration order and state updates.
  int task_edge_choice_count(int task) const {
    return static_cast<int>(tasks_[task].AvailEdgeServerList.size());
  }
  // Implement operation_time for this module; retain its input/output contract,
  // iteration order and state updates.
  double operation_time(int operation) const {
    return operation_times_[operation];
  }
  // Implement operation_device_choice_count for this module; retain its input/output
  // contract, iteration order and state updates.
  int operation_device_choice_count(int operation) const {
    return static_cast<int>(eligible_devices_[operation].size());
  }
  double evaluate(const std::vector<double> &solution);
  double evaluate_proxy_lazy(const std::function<double(int)> &value_at,
                             const std::function<double *()> &materialize);

private:
  int cloud_count_;
  int edge_count_;
  int device_count_;
  int task_count_;
  int job_count_;
  int operations_per_job_;
  int operation_count_;
  std::vector<CETask> tasks_;
  std::vector<double> operation_times_;
  std::vector<std::vector<DistanceValue>> edge_device_storage_;
  std::vector<std::vector<DistanceValue>> device_device_storage_;
  std::vector<DistanceValue *> edge_device_rows_;
  std::vector<DistanceValue *> device_device_rows_;
  std::vector<std::vector<int>> eligible_devices_;
  std::vector<double> energy_;
  std::vector<std::vector<int>> cloud_devices_;
  std::vector<std::vector<int>> edge_devices_;
  std::vector<std::vector<int>> cloud_load_;
  std::vector<std::vector<int>> edge_load_;
  std::vector<std::vector<int>> device_load_;
  std::vector<std::vector<int>> coupled_devices_;
  std::vector<std::map<int, double>> edge_device_communication_;
  std::vector<std::vector<double>> start_storage_;
  std::vector<std::vector<double>> end_storage_;
  std::vector<double *> start_rows_;
  std::vector<double *> end_rows_;
  std::vector<double> task_start_;
  std::vector<double> task_end_;
  std::vector<double> edge_x_;
  std::vector<double> edge_y_;
  std::vector<double> device_x_;
  std::vector<double> device_y_;
  static DistanceValue encode_distance(double value);
  void load_data(const std::string &path);
  void load_power(const std::string &path);
};
} // namespace standalone_ced
#endif
