#pragma once
#include <algorithm>
template <class A, class B> inline auto min(A a, B b) { return a < b ? a : b; }
template <class A, class B> inline auto max(A a, B b) { return a > b ? a : b; }

#ifndef _WIN64
extern "C" long __cdecl GuardedCall(long(__cdecl *)(void *), void *,
                                    long(__cdecl *)(void *), void *);
template <class Try, class Fail> long Guard(Try attempt, Fail failed) {
  return GuardedCall(
      [](void *p) { return (*static_cast<Try *>(p))(); }, &attempt,
      [](void *p) { return (*static_cast<Fail *>(p))(); }, &failed);
}
#endif
