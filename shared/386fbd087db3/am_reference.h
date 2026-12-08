// Adaptive mutation probabilities and feedback for the selected DTGP-AM tree scopes.
// Publication cleanup only; executable semantics are checked against the frozen source.

// Implement beta_density for this module; retain its input/output contract, iteration
// order and state updates.
double beta_density(double x, double alpha) {
  constexpr double beta = 8.0;
  if (x <= 0.0 || x >= 1.0)
    return 0.0;
  const double normalizer =
      std::tgamma(alpha + beta) / (std::tgamma(alpha) * std::tgamma(beta));
  return normalizer * std::pow(x, alpha - 1.0) * std::pow(1.0 - x, beta - 1.0);
}

// Implement tree_probabilities for this module; retain its input/output contract,
// iteration order and state updates.
std::array<double, 3> tree_probabilities(double alpha) {
  std::array<double, 3> area{{0.0, 0.0, 0.0}};
  constexpr int slices = 600;
  for (int i = 0; i < slices; ++i) {
    const double x = (i + 0.5) / slices;
    const int region = x < 0.33 ? 0 : (x < 0.66 ? 1 : 2);
    area[region] += beta_density(x, alpha) / slices;
  }
  const double sum = area[0] + area[1] + area[2];
  for (double &value : area)
    value /= sum;
  return area;
}
