"""Offline Windows probe: fixed fictional bytes only, no real cookies/tools."""
import ctypes
from ctypes import wintypes as w
import errno
import os
from pathlib import Path
import tempfile

k = ctypes.WinDLL('kernel32', use_last_error=True)
k.CreateFileW.argtypes = [w.LPCWSTR, w.DWORD, w.DWORD, w.LPVOID, w.DWORD, w.DWORD, w.HANDLE]
k.CreateFileW.restype = w.HANDLE
k.CloseHandle.argtypes = [w.HANDLE]
k.CloseHandle.restype = w.BOOL
k.SetFileInformationByHandle.argtypes = [w.HANDLE, ctypes.c_int, w.LPVOID, w.DWORD]
k.SetFileInformationByHandle.restype = w.BOOL
class FileDispositionInfo(ctypes.Structure):
    _fields_ = [('DeleteFile', ctypes.c_ubyte)]

INVALID = ctypes.c_void_p(-1).value
DATA = b'FICTIONAL-PYTHON-SHARING-PROBE'
root = Path(tempfile.mkdtemp(prefix='dsh-python-sharing-'))
print('Probe directory (retained on failure):', root, flush=True)
checks = 0

def check(ok, text):
    global checks
    checks += 1
    if not ok:
        raise AssertionError(text)

for delete_access in (True, False):
    path = root / ('with-delete.bin' if delete_access else 'without-delete.bin')
    # Create/write using Python before opening our long-lived metadata handle.
    with path.open('xb') as stream:
        stream.write(DATA)
        stream.flush()
    handle = k.CreateFileW(str(path), 0x80000000 | (0x10000 if delete_access else 0),
                           1 | 2, None, 3, 0x00200000, None)
    if handle == INVALID:
        raise ctypes.WinError(ctypes.get_last_error())
    try:
        try:
            with path.open('r+b') as stream:
                check(not delete_access, 'DELETE handle unexpectedly allowed ordinary Python open')
                check(stream.read() == DATA, 'fictional bytes mismatch')
                stream.seek(0)
                check(stream.write(DATA) == len(DATA), 'incomplete fictional rewrite')
                stream.flush()
            opened = True
        except PermissionError as exc:
            check(delete_access and exc.errno == errno.EACCES, 'unexpected Python open rejection')
            opened = False
        check(opened != delete_access, 'unexpected sharing compatibility')
        if delete_access:
            flag = FileDispositionInfo(1)
            if not k.SetFileInformationByHandle(handle, 4, ctypes.byref(flag), ctypes.sizeof(flag)):
                raise ctypes.WinError(ctypes.get_last_error())
    finally:
        if not k.CloseHandle(handle):
            raise ctypes.WinError(ctypes.get_last_error())
    if not delete_access:
        # Fixed stable test namespace only. Not a production path-reopen strategy.
        cleanup = k.CreateFileW(str(path), 0x10000, 1 | 2, None, 3, 0x00200000, None)
        if cleanup == INVALID:
            raise ctypes.WinError(ctypes.get_last_error())
        try:
            flag = FileDispositionInfo(1)
            if not k.SetFileInformationByHandle(cleanup, 4, ctypes.byref(flag), ctypes.sizeof(flag)):
                raise ctypes.WinError(ctypes.get_last_error())
        finally:
            if not k.CloseHandle(cleanup):
                raise ctypes.WinError(ctypes.get_last_error())
    check(not path.exists(), 'fixed test path still exists')
os.rmdir(root)  # Exact empty directory only; no recursive cleanup or fallback.
print(f'PythonFileSharing: {checks} checks, 0 failures')
