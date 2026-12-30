; Avoid a declaration conflict with legacy closefd return types.
.export _end_directory
.import _closefd
_end_directory = _closefd
