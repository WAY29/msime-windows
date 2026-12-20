#include "compat.h"
#include <windows.h>

int main() {
  for (int i = 0; i < 100; ++i) {
    const auto failed = [] { return E_FAIL; };
    if (Guard([] { return S_OK; }, failed) != S_OK ||
        Guard(
            [] {
              RaiseException(0xe0000001, 0, 0, nullptr);
              return S_OK;
            },
            failed) != E_FAIL)
      return 1;
  }
}
