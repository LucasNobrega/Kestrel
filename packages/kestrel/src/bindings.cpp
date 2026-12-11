#include <nanobind/nanobind.h>
#include <nanobind/stl/string_view.h>

#include "kestrel/kestrel.hpp"

namespace nb = nanobind;

NB_MODULE(_core, m) {
  m.doc() = "Kestrel C++ core";
  m.def("version", &kestrel::version);
}
