#include <msctf.h>
#include <windows.h>

// Load only the sibling build output. Never activate the registered input
// service or take focus.
int main() {
  if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)))
    return 1;
  const GUID clsid = {0xe3062e9a,
                      0xd834,
                      0x4637,
                      {0x89, 0x58, 0xed, 0x8c, 0xfa, 0x42, 0x7d, 0x01}};
  HMODULE dll = LoadLibraryExW(L"MetasequoiaImeTsf.dll", nullptr,
                               LOAD_LIBRARY_SEARCH_APPLICATION_DIR |
                                   LOAD_LIBRARY_SEARCH_SYSTEM32);
  if (!dll)
    return 2;
  auto create = reinterpret_cast<decltype(&DllGetClassObject)>(
      GetProcAddress(dll, "DllGetClassObject"));
  IClassFactory *factory = nullptr;
  if (!create ||
      create(clsid, IID_IClassFactory, reinterpret_cast<void **>(&factory)) !=
          S_OK ||
      !factory)
    return 3;
  ITfTextInputProcessorEx *tip = nullptr;
  if (factory->CreateInstance(nullptr, IID_ITfTextInputProcessorEx,
                              reinterpret_cast<void **>(&tip)) != S_OK ||
      !tip)
    return 4;
  tip->Release();
  factory->Release();
  FreeLibrary(dll);
  CoUninitialize();
}
