// SPDX-License-Identifier: BSD-3-Clause
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
#include "cancel.h"

namespace verb_s3 {

double RetryDelay(int failures) {
  switch (failures) {
    case 1:
      return 0.1;
    case 2:
      return 0.4;
    case 3:
      return 1.6;
    default:
      return 5;
  }
}

}  // namespace verb_s3
