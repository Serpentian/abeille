#include "user/include/task.hpp"

#include <cmath>
#include <sstream>
#include <vector>

namespace abeille {
namespace user {

std::vector<int64_t> primeFactors(int64_t n) {
  std::vector<int64_t> prime_factors;
  while (n % 2 == 0) {
    n /= 2;
    prime_factors.push_back(2);
  }

  for (int64_t i = 3; i <= std::sqrt(n); i = i + 2) {
    while (n % i == 0) {
      n = n / i;
      prime_factors.push_back(i);
    }
  }

  if (n > 2) {
    prime_factors.push_back(n);
  }

  return prime_factors;
}

error ProcessTaskData(const Task::Data &task_data, Task::Result &task_result) {
  Task::PrimeFactors prime_factors;
  for (int64_t elem : task_data.data()) {
    auto result = std::move(primeFactors(elem));

    prime_factors.set_number(elem);
    prime_factors.mutable_prime_factors()->Add(result.begin(), result.end());

    task_result.mutable_result()->Add(std::move(prime_factors));
  }

  return error();
}

std::string TaskResultAsString(const Task::Result &task_result) {
  std::stringstream sstream;

  for (const auto &result : task_result.result()) {
    sstream << result.number() << " = [";

    int64_t size = result.prime_factors().size();
    const auto &prime_factors = result.prime_factors();
    for (int64_t i = 0; i < size - 1; ++i) {
      sstream << prime_factors[i] << " * ";
    }
    if (size > 0) {
      sstream << result.prime_factors()[size - 1];
    }

    sstream << "], ";
  }

  return sstream.str();
}

}  // namespace user
}  // namespace abeille
