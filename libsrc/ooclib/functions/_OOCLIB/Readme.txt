This directory holds various "internals" of PDCLib:

- definitions of helper functions not specified by the standard (hidden in the
  _OOCLIB_* namespace);

- definitions of data objects, both internal (like _OOCLIB_digits) and specified by
  the standard (_OOCLIB_errno);

- test drivers for functionality that does not have its own implementation
  file to put the test driver in (stdarg).
