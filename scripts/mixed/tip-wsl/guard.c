typedef long(__cdecl *Call)(void *);
long __cdecl GuardedCall(Call call, void *data, Call failed, void *failure) {
  __try {
    return call(data);
  } __except (1) {
    return failed(failure);
  }
}
