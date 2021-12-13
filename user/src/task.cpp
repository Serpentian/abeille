#include "user/include/task.hpp"

#include <iostream>

namespace abeille {
namespace user {

// sum
error ProcessTaskData(const Task::Data &task_data, Task::Result &task_result) {
  int sum = 0;
  for (int elem : task_data.data()) {
    sum += elem;
  }

  task_result.set_result(sum);

  return error();
}

// product
// error ProcessTaskData(const Task::Data &task_data, Task::Result &task_result) {
//   int product = 1;
//   for (int elem : task_data.data()) {
//     product *= elem;
//   }

//   task_result.set_result(product);

//   return error();
// }

std::string TaskResultAsString(const Task::Result &task_result) { return std::to_string(task_result.result()); }

}  // namespace user
}  // namespace abeille
