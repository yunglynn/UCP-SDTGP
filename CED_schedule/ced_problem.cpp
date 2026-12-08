// CED problem ownership and I/O. Validate input records, allocate evaluator state, and
// forward exact or proxy evaluations without changing their order. Publication cleanup
// only; executable semantics are checked against the frozen source.

#include "ced_problem.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <stdexcept>
namespace standalone_ced {
namespace {
template <typename T>
// Implement read_value for this module; retain its input/output contract, iteration
// order and state updates.
void read_value(std::istream &input, T &value, const char *field) {
  if (!(input >> value))
    throw std::runtime_error(std::string("invalid CED data while reading ") + field);
}
// Implement read_index_vector for this module; retain its input/output contract,
// iteration order and state updates.
void read_index_vector(std::istream &input, std::vector<int> &values, int upper_bound,
                       const char *field) {
  int count = 0;
  read_value(input, count, field);
  values.clear();
  values.reserve(count > 0 ? static_cast<size_t>(count) : 0U);
  for (int i = 0; i < count; ++i) {
    int value = 0;
    read_value(input, value, field);
    if (value >= 0 && value < upper_bound)
      values.push_back(value);
  }
}
} // namespace
// Implement encode_distance for this module; retain its input/output contract,
// iteration order and state updates.
DistanceValue CedProblem::encode_distance(double value) {
  const double scaled = value / DISTANCE_SCALE;
  if (scaled <= 0.0)
    return 0;
  if (scaled >= 65535.0)
    return 65535;
  return static_cast<DistanceValue>(scaled + 0.5);
}
CedProblem::CedProblem(int cloud_count, int edge_count, int device_count,
                       int task_count, int operations_per_job,
                       const std::string &data_path, const std::string &power_path)
    : cloud_count_(cloud_count), edge_count_(edge_count), device_count_(device_count),
      task_count_(task_count), job_count_(task_count),
      operations_per_job_(operations_per_job),
      operation_count_(task_count * operations_per_job), tasks_(task_count),
      operation_times_(operation_count_), eligible_devices_(operation_count_),
      energy_(11), cloud_devices_(cloud_count), edge_devices_(edge_count),
      cloud_load_(cloud_count), edge_load_(edge_count), device_load_(device_count),
      coupled_devices_(task_count), edge_device_communication_(edge_count),
      start_storage_(static_cast<size_t>(job_count_) * operations_per_job_),
      end_storage_(static_cast<size_t>(job_count_) * operations_per_job_),
      start_rows_(job_count_), end_rows_(job_count_), task_start_(task_count),
      task_end_(task_count) {
  for (int i = 0; i < job_count_; ++i) {
    start_rows_[i] =
        start_storage_.data() + static_cast<size_t>(i) * operations_per_job_;
    end_rows_[i] = end_storage_.data() + static_cast<size_t>(i) * operations_per_job_;
  }
  load_data(data_path);
  load_power(power_path);
}
CedProblem::~CedProblem() = default;
// Read the original dense/compact benchmark format and validate each record before
// exposing the instance.
void CedProblem::load_data(const std::string &path) {
  std::ifstream input(path);
  if (!input)
    throw std::runtime_error("cannot open CED data file: " + path);
  if (task_count_ >= 1000000) {
    std::string magic;
    read_value(input, magic, "compact header");
    if (magic != "CED_COMPACT_V1")
      throw std::runtime_error("unexpected compact CED header");
    int edges = 0, devices = 0;
    read_value(input, edges, "compact edge count");
    read_value(input, devices, "compact device count");
    if (edges != edge_count_ || devices != device_count_)
      throw std::runtime_error("compact CED geometry dimensions do not match");
    edge_x_.resize(edge_count_);
    edge_y_.resize(edge_count_);
    device_x_.resize(device_count_);
    device_y_.resize(device_count_);
    for (int i = 0; i < edge_count_; ++i) {
      read_value(input, edge_x_[i], "edge x");
      read_value(input, edge_y_[i], "edge y");
    }
    for (int i = 0; i < device_count_; ++i) {
      read_value(input, device_x_[i], "device x");
      read_value(input, device_y_[i], "device y");
    }
    CED_SetCompactGeometry(edge_x_.data(), edge_y_.data(), device_x_.data(),
                           device_y_.data(), edge_count_, device_count_);
  } else {
    edge_device_storage_.assign(edge_count_, std::vector<DistanceValue>(device_count_));
    device_device_storage_.assign(device_count_,
                                  std::vector<DistanceValue>(device_count_));
    edge_device_rows_.resize(edge_count_);
    device_device_rows_.resize(device_count_);
    for (int i = 0; i < edge_count_; ++i) {
      edge_device_rows_[i] = edge_device_storage_[i].data();
      for (int j = 0; j < device_count_; ++j) {
        double distance = 0.0;
        read_value(input, distance, "edge-device distance");
        edge_device_storage_[i][j] = encode_distance(distance);
      }
    }
    for (int i = 0; i < device_count_; ++i) {
      device_device_rows_[i] = device_device_storage_[i].data();
      for (int j = 0; j < device_count_; ++j) {
        double distance = 0.0;
        read_value(input, distance, "device-device distance");
        device_device_storage_[i][j] = encode_distance(distance);
      }
    }
  }
  for (double &value : operation_times_)
    read_value(input, value, "manufacturing operation time");
  for (int i = 0; i < task_count_; ++i) {
    read_value(input, tasks_[i].Computation, "task computation");
    read_value(input, tasks_[i].Communication, "task communication");
    read_index_vector(input, tasks_[i].Precedence, task_count_, "precedence");
    read_index_vector(input, tasks_[i].Interact, task_count_, "interaction");
    read_index_vector(input, tasks_[i].Start_Pre, task_count_, "start relation");
    read_index_vector(input, tasks_[i].End_Pre, task_count_, "end relation");
    read_value(input, tasks_[i].Job_Constraints, "job constraint");
  }
  for (int i = 0; i < operation_count_; ++i) {
    read_index_vector(input, eligible_devices_[i], device_count_, "eligible device");
    if (eligible_devices_[i].empty())
      eligible_devices_[i].push_back(0);
  }
  for (int i = 0; i < task_count_; ++i) {
    read_index_vector(input, tasks_[i].AvailEdgeServerList, edge_count_,
                      "available edge server");
    if (tasks_[i].AvailEdgeServerList.empty())
      tasks_[i].AvailEdgeServerList.push_back(0);
  }
}
// Read the same benchmark power curve without modifying units or normalization.
void CedProblem::load_power(const std::string &path) {
  std::ifstream input(path);
  if (!input)
    throw std::runtime_error("cannot open power file: " + path);
  for (double &value : energy_)
    read_value(input, value, "power coefficient");
}
// Forward an exact schedule evaluation and retain the original evaluator/counter side
// effects.
double CedProblem::evaluate(const std::vector<double> &solution) {

  if (static_cast<int>(solution.size()) != dimension())
    throw std::invalid_argument("CED solution has an invalid dimension");
  return CED_Schedule(
      const_cast<double *>(solution.data()), cloud_count_, edge_count_, device_count_,
      task_count_, job_count_, operations_per_job_, tasks_.data(),
      operation_times_.data(),
      edge_device_rows_.empty() ? nullptr : edge_device_rows_.data(),
      device_device_rows_.empty() ? nullptr : device_device_rows_.data(),
      eligible_devices_.data(), energy_.data(), cloud_devices_.data(),
      edge_devices_.data(), cloud_load_.data(), edge_load_.data(), device_load_.data(),
      coupled_devices_.data(), edge_device_communication_.data(), start_rows_.data(),
      end_rows_.data(), task_start_.data(), task_end_.data());
}

// Implement evaluate_proxy_lazy for this module; retain its input/output contract,
// iteration order and state updates.
double CedProblem::evaluate_proxy_lazy(const std::function<double(int)> &value_at,
                                       const std::function<double *()> &materialize) {
  CED_SetProxyReduceTrueCheckHint(false, 0.);
  double value = CED_Schedule_ParallelProxy_Lazy(
      value_at, materialize, cloud_count_, edge_count_, device_count_, task_count_,
      job_count_, operations_per_job_, tasks_.data(), operation_times_.data(),
      edge_device_rows_.empty() ? nullptr : edge_device_rows_.data(),
      device_device_rows_.empty() ? nullptr : device_device_rows_.data(),
      eligible_devices_.data(), energy_.data(), cloud_devices_.data(),
      edge_devices_.data(), cloud_load_.data(), edge_load_.data(), device_load_.data(),
      coupled_devices_.data(), edge_device_communication_.data(), start_rows_.data(),
      end_rows_.data(), task_start_.data(), task_end_.data());
  CED_ClearProxyPolicyHint();
  return value;
}

} // namespace standalone_ced
