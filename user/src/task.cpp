#include "user/include/task.hpp"

#include <cmath>
#include <sstream>
#include <vector>

namespace abeille {
namespace user {

std::vector<uint64_t> primeFactors(uint64_t n) {
  std::vector<uint64_t> prime_factors;
  while (n % 2 == 0) {
    n /= 2;
    prime_factors.push_back(2);
  }

  for (uint64_t i = 3; i <= std::sqrt(n); i = i + 2) {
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
  for (uint64_t elem : task_data.data()) {
    auto result = task_result.add_result();
    result->set_number(elem);

    auto prime_factors = primeFactors(elem);
    *result->mutable_prime_factors() = {prime_factors.begin(),
                                        prime_factors.end()};
  }

  return error();
}

}  // namespace user
}  // namespace abeille
