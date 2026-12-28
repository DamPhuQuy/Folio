#pragma once

#include <functional>

// Borrow the callable only for the duration of a synchronous call.
template<class Signature>
#ifdef __cpp_lib_function_ref
using FunctionRef = std::function_ref<Signature>;
#else
using FunctionRef = const std::function<Signature> &;
#endif
