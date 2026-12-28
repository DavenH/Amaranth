"""Native X11/XTest input and window wrappers for the SDK hosting probes.

No Qt event injection. Existing PID, title, focus and WM-close policies are kept
here with the native window operations; SDK run orchestration stays in the runner.
"""

import ctypes as C
import ctypes.util
from datetime import datetime, timezone
import os
import time


POLL_INTERVAL = 0.05


def timestamp():
    return datetime.now(timezone.utc).isoformat(timespec="milliseconds")


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


class XWindowAttributes(C.Structure):
    _fields_ = [
        ("x", C.c_int), ("y", C.c_int), ("width", C.c_int), ("height", C.c_int),
        ("border_width", C.c_int), ("depth", C.c_int), ("visual", C.c_void_p),
        ("root", C.c_ulong), ("window_class", C.c_int), ("bit_gravity", C.c_int),
        ("win_gravity", C.c_int), ("backing_store", C.c_int),
        ("backing_planes", C.c_ulong), ("backing_pixel", C.c_ulong),
        ("save_under", C.c_int), ("colormap", C.c_ulong),
        ("map_installed", C.c_int), ("map_state", C.c_int),
        ("all_event_masks", C.c_long), ("your_event_mask", C.c_long),
        ("do_not_propagate_mask", C.c_long), ("override_redirect", C.c_int),
        ("screen", C.c_void_p),
    ]


class XErrorEvent(C.Structure):
    _fields_ = [
        ("type", C.c_int), ("display", C.c_void_p), ("resourceid", C.c_ulong),
        ("serial", C.c_ulong), ("error_code", C.c_ubyte),
        ("request_code", C.c_ubyte), ("minor_code", C.c_ubyte),
    ]


class XClientMessageData(C.Union):
    _fields_ = [("b", C.c_char * 20), ("s", C.c_short * 10), ("l", C.c_long * 5)]


class XClientMessageEvent(C.Structure):
    _fields_ = [
        ("type", C.c_int), ("serial", C.c_ulong), ("send_event", C.c_int),
        ("display", C.c_void_p), ("window", C.c_ulong), ("message_type", C.c_ulong),
        ("format", C.c_int), ("data", XClientMessageData),
    ]


class XEvent(C.Union):
    _fields_ = [("xclient", XClientMessageEvent), ("pad", C.c_long * 24)]


class NativeX11:
    """Literal ctypes wrappers around libX11 and libXtst's public C APIs."""

    def __init__(self, record, pause):
        self.record = record
        self.pause = pause
        self.display = None
        self.keys_down = set()
        self.buttons_down = set()
        self.errors = []
        self.checked_errors = 0
        self.original_pointer = None
        self.original_handler = None
        x11 = C.util.find_library("X11")
        xtst = C.util.find_library("Xtst")
        require(x11 and xtst, "libX11 and libXtst are required (xdotool is not used)")
        self.x = C.CDLL(x11)
        self.xt = C.CDLL(xtst)
        self._bind_apis()
        self.display = self.x.XOpenDisplay(None)
        require(self.display, "Cannot open DISPLAY; use an unlocked X11 desktop")
        try:
            callback = C.CFUNCTYPE(C.c_int, C.c_void_p, C.POINTER(XErrorEvent))
            self.error_handler = callback(self._on_error)
            self.original_handler = self.x.XSetErrorHandler(C.cast(self.error_handler, C.c_void_p))
            self.screen = self.x.XDefaultScreen(self.display)
            self.root = self.x.XRootWindow(self.display, self.screen)
            self.size = (self.x.XDisplayWidth(self.display, self.screen),
                         self.x.XDisplayHeight(self.display, self.screen))
            extension = [C.c_int() for _ in range(4)]
            require(self.xt.XTestQueryExtension(self.display, *(C.byref(v) for v in extension)),
                    "X server does not support the XTEST extension")
            self.original_pointer, modifiers = self.query_pointer()
            self.require_idle_input(modifiers)
            self.record("x11Ready", display=os.environ.get("DISPLAY"), screen=self.screen,
                        desktopSize=self.size, pointer=self.original_pointer,
                        xtestVersion=[extension[2].value, extension[3].value])
        except BaseException:
            self.close()
            raise

    @staticmethod
    def _bind(library, name, result, *arguments):
        function = getattr(library, name)
        function.restype = result
        function.argtypes = list(arguments)

    def _bind_apis(self):
        d, w, i, u = C.c_void_p, C.c_ulong, C.c_int, C.c_uint
        ip, wp = C.POINTER(i), C.POINTER(w)
        bind = self._bind
        for name, result, arguments in (
            ("XOpenDisplay", d, [C.c_char_p]), ("XCloseDisplay", i, [d]),
            ("XDefaultScreen", i, [d]), ("XRootWindow", w, [d, i]),
            ("XDisplayWidth", i, [d, i]), ("XDisplayHeight", i, [d, i]),
            ("XSync", i, [d, i]), ("XSetErrorHandler", d, [d]),
            ("XStringToKeysym", w, [C.c_char_p]), ("XKeysymToKeycode", C.c_ubyte, [d, w]),
            ("XKeycodeToKeysym", w, [d, C.c_ubyte, i]),
            ("XQueryPointer", i, [d, w, wp, wp, ip, ip, ip, ip, C.POINTER(u)]),
            ("XQueryKeymap", i, [d, C.POINTER(C.c_char)]),
            ("XQueryTree", i, [d, w, wp, wp, C.POINTER(wp), C.POINTER(u)]),
            ("XInternAtom", w, [d, C.c_char_p, i]),
            ("XGetWindowProperty", i,
             [d, w, w, C.c_long, C.c_long, i, w, wp, ip, wp, wp, C.POINTER(d)]),
            ("XFetchName", i, [d, w, C.POINTER(d)]), ("XFree", i, [d]),
            ("XGetWindowAttributes", i, [d, w, C.POINTER(XWindowAttributes)]),
            ("XRaiseWindow", i, [d, w]), ("XSetInputFocus", i, [d, w, i, w]),
            ("XGetInputFocus", i, [d, wp, ip]),
            ("XSendEvent", i, [d, w, i, C.c_long, C.POINTER(XEvent)]),
        ):
            bind(self.x, name, result, *arguments)
        bind(self.xt, "XTestQueryExtension", i, d, ip, ip, ip, ip)
        bind(self.xt, "XTestFakeMotionEvent", i, d, i, i, i, w)
        bind(self.xt, "XTestFakeButtonEvent", i, d, u, i, w)
        bind(self.xt, "XTestFakeKeyEvent", i, d, u, i, w)

    def _on_error(self, display, event):
        error = event.contents
        self.errors.append({"code": error.error_code, "request": error.request_code,
                            "resource": error.resourceid, "timestamp": timestamp()})
        return 0

    def sync(self):
        self.x.XSync(self.display, 0)
        errors = self.errors[self.checked_errors:]
        self.checked_errors = len(self.errors)
        # Window discovery may race a destroyed client (BadWindow = 3).
        require(not any(error["code"] != 3 for error in errors),
                "X11 request failed; see x11Errors in result.json")

    def query_pointer(self):
        root, child = C.c_ulong(), C.c_ulong()
        rx, ry, wx, wy = (C.c_int() for _ in range(4))
        state = C.c_uint()
        require(self.x.XQueryPointer(self.display, self.root, C.byref(root), C.byref(child),
                                    C.byref(rx), C.byref(ry), C.byref(wx), C.byref(wy),
                                    C.byref(state)), "Cannot query pointer on the target X screen")
        return (rx.value, ry.value), state.value

    def require_idle_input(self, modifiers):
        # Num Lock is harmless for these alphabetic keys; other modifiers are not.
        require(not modifiers & 0xEF, "Release modifiers and disable Caps Lock before running")
        require(not modifiers & 0x1F00, "Release mouse buttons before running")
        keys = C.create_string_buffer(32)
        self.x.XQueryKeymap(self.display, keys)
        require(not any(keys.raw), "Release all keyboard keys before running")

    def move(self, position):
        x, y = position
        require(0 <= x < self.size[0] and 0 <= y < self.size[1],
                "Native input coordinate is outside the desktop: " + str(position))
        require(self.xt.XTestFakeMotionEvent(self.display, self.screen, x, y, 0),
                "XTestFakeMotionEvent failed")
        self.sync()
        self.record("motion", native=[x, y])
        self.pause(0.12)

    def button(self, pressed):
        require(self.xt.XTestFakeButtonEvent(self.display, 1, int(pressed), 0),
                "XTestFakeButtonEvent failed")
        if pressed:
            self.buttons_down.add(1)
        else:
            self.buttons_down.discard(1)
        self.sync()
        self.record("button", button=1, pressed=pressed, native=self.query_pointer()[0])
        self.pause(0.06)

    def click(self, position):
        self.move(position)
        try:
            self.button(True)
        finally:
            if 1 in self.buttons_down:
                self.button(False)

    def keycode(self, name):
        symbol = self.x.XStringToKeysym(name.encode("ascii"))
        code = self.x.XKeysymToKeycode(self.display, symbol) if symbol else 0
        require(code, "No native X11 keycode for " + repr(name))
        return code

    def key(self, code, pressed):
        require(self.xt.XTestFakeKeyEvent(self.display, code, int(pressed), 0),
                "XTestFakeKeyEvent failed")
        if pressed:
            self.keys_down.add(code)
        else:
            self.keys_down.discard(code)
        self.sync()
        self.record("key", keycode=code, pressed=pressed)

    def chord(self, *names, settle=True):
        codes = [self.keycode(name) for name in names]
        try:
            for code in codes:
                self.key(code, True)
        finally:
            for code in reversed(codes):
                if code in self.keys_down:
                    self.key(code, False)
        if settle:
            self.pause(0.12)

    def type_ascii(self, text):
        require(text.isascii(), "Only ASCII native typing is supported")
        for character in text:
            name = "space" if character == " " else character
            code = self.keycode(name)
            symbol = ord(character)
            levels = [self.x.XKeycodeToKeysym(self.display, code, level) for level in (0, 1)]
            require(symbol in levels, "ASCII typing requires the character in keyboard group 1: " + name)
            shifted = levels[0] != symbol
            shift = self.keycode("Shift_L")
            try:
                if shifted:
                    self.key(shift, True)
                self.key(code, True)
                self.key(code, False)
            finally:
                for held in (code, shift):
                    if held in self.keys_down:
                        self.key(held, False)
            self.pause(0.02)

    def property32(self, window, name):
        atom = self.x.XInternAtom(self.display, name.encode("ascii"), 1)
        if not atom:
            return []
        kind, count, remaining = C.c_ulong(), C.c_ulong(), C.c_ulong()
        fmt, data = C.c_int(), C.c_void_p()
        status = self.x.XGetWindowProperty(self.display, window, atom, 0, 4096, 0, 0,
                                           C.byref(kind), C.byref(fmt), C.byref(count),
                                           C.byref(remaining), C.byref(data))
        try:
            if status != 0 or fmt.value != 32 or not data.value:
                return []
            # Xlib expands format-32 properties into native unsigned longs.
            values = C.cast(data, C.POINTER(C.c_ulong))
            return [values[index] for index in range(count.value)]
        finally:
            if data.value:
                self.x.XFree(data)

    def query_tree(self, window):
        root, parent, count = C.c_ulong(), C.c_ulong(), C.c_uint()
        children = C.POINTER(C.c_ulong)()
        success = self.x.XQueryTree(self.display, window, C.byref(root), C.byref(parent),
                                    C.byref(children), C.byref(count))
        try:
            if not success:
                return 0, 0, []
            return root.value, parent.value, [children[index] for index in range(count.value)]
        finally:
            if children:
                self.x.XFree(children)

    def children(self, window):
        return self.query_tree(window)[2]

    def ancestors(self, window):
        chain = []
        for _ in range(64):
            require(window > 1 and window not in chain, "Invalid/cyclic X11 window ancestry")
            chain.append(window)
            if window == self.root:
                return chain
            root, window, _ = self.query_tree(window)
            require(root == self.root, "X11 window disappeared or belongs to another screen")
        raise RuntimeError("X11 window ancestry exceeded 64 levels")

    def editor_client(self, native_window, pid):
        require(isinstance(native_window, int) and not isinstance(native_window, bool) and native_window > 1,
                "Diagnostics must supply nativeWindowId as an X11 integer")
        chain = self.ancestors(native_window)
        clients = set(self.property32(self.root, "_NET_CLIENT_LIST"))
        clients.update(self.property32(self.root, "_NET_CLIENT_LIST_STACKING"))
        matches = [window for window in chain[1:-1]
                   if (not clients or window in clients) and self.property32(window, "_NET_WM_PID") == [pid]]
        require(len(matches) == 1, "No unique host-owned JUCE editor ancestor for nativeWindowId: " + repr(chain))
        client = matches[0]
        for window in chain[:chain.index(client)]:
            require(self.property32(window, "_NET_WM_PID") in ([], [pid]),
                    "Qt view ancestry contains a window owned by another process")
        attributes = XWindowAttributes()
        require(self.x.XGetWindowAttributes(self.display, client, C.byref(attributes))
                and attributes.map_state == 2 and not attributes.override_redirect,
                "Host-owned JUCE editor client is not viewable")
        self.sync()
        return client, chain

    def client_has_focus(self, client):
        focus, revert = C.c_ulong(), C.c_int()
        self.x.XGetInputFocus(self.display, C.byref(focus), C.byref(revert))
        if focus.value <= 1:
            return False
        return client in self.ancestors(focus.value)

    def wait_client_focus(self, client, timeout, managed=False):
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            active = not managed or self.property32(self.root, "_NET_ACTIVE_WINDOW") == [client]
            if active and self.client_has_focus(client):
                return True
            self.pause(POLL_INTERVAL)
        return False

    def send_client_message(self, window, message_type, data, destination, event_mask):
        require(len(data) <= 5, "X11 format-32 ClientMessage holds at most five longs")
        event = XEvent()
        event.xclient.type = 33  # ClientMessage.
        event.xclient.send_event = 1
        event.xclient.display = self.display
        event.xclient.window = window
        event.xclient.message_type = message_type
        event.xclient.format = 32
        for index, value in enumerate(data):
            event.xclient.data.l[index] = value
        sent = self.x.XSendEvent(self.display, destination, 0, event_mask, C.byref(event))
        self.sync()
        return bool(sent)

    def request_activation(self, client):
        atom = self.x.XInternAtom(self.display, b"_NET_ACTIVE_WINDOW", 1)
        if not atom or atom not in self.property32(self.root, "_NET_SUPPORTED"):
            return False
        active = self.property32(self.root, "_NET_ACTIVE_WINDOW")
        # EWMH pager source, CurrentTime, previously active client.
        return self.send_client_message(client, atom, [2, 0, active[0] if active else 0],
                                        self.root, (1 << 20) | (1 << 19))

    def close_editor_wm(self, native_window, pid):
        client, chain = self.editor_client(native_window, pid)
        title = self.title(client)
        require("Amaranth Qt Hosting Lab" in title,
                "Refusing WM close: PID-owned editor title does not identify Amaranth Qt Hosting Lab: " + repr(title))
        protocols = self.x.XInternAtom(self.display, b"WM_PROTOCOLS", 1)
        delete_window = self.x.XInternAtom(self.display, b"WM_DELETE_WINDOW", 1)
        require(protocols and delete_window and delete_window in self.property32(client, "WM_PROTOCOLS"),
                "PID-owned SDK plugin editor does not advertise WM_DELETE_WINDOW")
        require(self.property32(client, "_NET_WM_PID") == [pid], "SDK editor PID ownership changed before WM close")
        self.record("nativeWmEditorCloseRequested", nativeWindowId=native_window, client=client,
                    ancestry=chain, pid=pid, title=title, protocol="WM_PROTOCOLS/WM_DELETE_WINDOW")
        # ICCCM WM close goes directly to the SDK top-level client, not the Qt child or root.
        require(self.send_client_message(client, protocols, [delete_window, 0], client, 0),
                "Sending WM_DELETE_WINDOW to the SDK plugin editor failed")

    def activate_editor(self, native_window, pid):
        client, chain = self.editor_client(native_window, pid)
        if self.request_activation(client) and self.wait_client_focus(client, 0.75, managed=True):
            method = "_NET_ACTIVE_WINDOW"
        else:
            # Raise the WM frame too: raising its nested client alone cannot unocclude it.
            self.x.XRaiseWindow(self.display, chain[-2])
            if chain[-2] != client:
                self.x.XRaiseWindow(self.display, client)
            # Never focus the Qt child; the subsequent click must acquire Qt focus naturally.
            self.x.XSetInputFocus(self.display, client, 2, 0)
            self.sync()
            require(self.wait_client_focus(client, 0.75), "JUCE editor did not acquire native input focus")
            method = "XRaiseWindow + XSetInputFocus(JUCE editor client)"
        self.record("activateEditor", nativeWindowId=native_window, client=client, ancestry=chain,
                    pid=pid, method=method)
        return client

    def title(self, window):
        # JUCE may publish UTF8_STRING in WM_NAME without setting _NET_WM_NAME;
        # XFetchName expects STRING and cannot reliably read that native title.
        for name in (b"_NET_WM_NAME", b"WM_NAME"):
            atom = self.x.XInternAtom(self.display, name, 1)
            if not atom:
                continue
            kind, count, remaining = C.c_ulong(), C.c_ulong(), C.c_ulong()
            fmt, data = C.c_int(), C.c_void_p()
            status = self.x.XGetWindowProperty(self.display, window, atom, 0, 4096, 0, 0,
                                               C.byref(kind), C.byref(fmt), C.byref(count),
                                               C.byref(remaining), C.byref(data))
            try:
                if status == 0 and fmt.value == 8 and (data.value or count.value == 0):
                    raw = C.string_at(data, count.value) if count.value else b""
                    return raw.decode("utf-8", errors="replace")
            finally:
                if data.value:
                    self.x.XFree(data)
        data = C.c_void_p()
        try:
            if self.x.XFetchName(self.display, window, C.byref(data)) and data.value:
                return C.string_at(data).decode("utf-8", errors="replace")
            return ""
        finally:
            if data.value:
                self.x.XFree(data)

    def discover_main_windows(self):
        ewmh = {name: self.property32(self.root, name)
                for name in ("_NET_CLIENT_LIST_STACKING", "_NET_CLIENT_LIST")}
        windows = {window for clients in ewmh.values() for window in clients}
        visited, pending = {self.root}, [self.root]
        truncated = len(windows) > 4096
        # Always walk the tree: nonempty EWMH properties may omit the live main client.
        for _ in range(4):
            if truncated or not pending:
                break
            following = []
            for parent in pending:
                for child in self.children(parent):
                    if child in visited:
                        continue
                    if child not in windows and len(windows) >= 4096:
                        truncated = True
                        break
                    visited.add(child)
                    windows.add(child)
                    following.append(child)
                if truncated:
                    break
            pending = following
        return sorted(windows)[:4096], {"ewmh": ewmh, "rootDescendants": len(visited) - 1,
                                       "depthLimit": 4, "windowLimit": 4096, "truncated": truncated}

    def describe_window(self, window):
        attributes = XWindowAttributes()
        available = self.x.XGetWindowAttributes(self.display, window, C.byref(attributes))
        return {"window": window, "title": self.title(window),
                "pid": self.property32(window, "_NET_WM_PID"),
                "attributes": {name: getattr(attributes, name) for name, _ in attributes._fields_}
                if available else None}

    @staticmethod
    def is_host_main_title(title):
        normalized = "".join(character for character in title.lower() if character.isalnum())
        return "host" in normalized and ("audio" in normalized or "jucepluginhost" in normalized)

    def select_host_main(self, pid):
        windows, discovery = self.discover_main_windows()
        descriptions = [self.describe_window(window) for window in windows]
        visible = [item for item in descriptions if item["title"] and item["attributes"]
                   and item["attributes"]["map_state"] == 2 and not item["attributes"]["override_redirect"]]
        candidates = [item for item in visible if item["pid"] == [pid]]
        preferred = [item for item in candidates if self.is_host_main_title(item["title"])]
        missing_pid = [item["window"] for item in visible
                       if self.is_host_main_title(item["title"]) and not item["pid"]]
        self.record("hostMainWindowDiscovery", expectedPid=pid, windows=descriptions,
                    candidates=[item["window"] for item in candidates],
                    preferred=[item["window"] for item in preferred], missingPid=missing_pid, **discovery)
        self.sync()
        require(not discovery["truncated"], "Main-window discovery exceeded 4096 windows; see hostMainWindowDiscovery")
        require(preferred or not missing_pid,
                "Main-window PID ownership blocker: host-titled windows lack _NET_WM_PID: " + repr(missing_pid)
                + "; refusing title-only focus; see hostMainWindowDiscovery")
        matches = preferred if preferred else candidates
        require(len(matches) == 1,
                "Cannot identify a unique PID-owned SDK host main window; see hostMainWindowDiscovery")
        return matches[0]

    def focus_host_main(self, pid):
        selected = self.select_host_main(pid)
        window, title = selected["window"], selected["title"]
        # Recheck ownership immediately before focus; discovery may include stale clients.
        require(self.property32(window, "_NET_WM_PID") == [pid], "SDK main-window PID ownership changed before focus")
        self.x.XRaiseWindow(self.display, window)
        self.x.XSetInputFocus(self.display, window, 2, 0)  # RevertToParent, CurrentTime.
        self.sync()
        self.record("focusHostMain", window=window, title=title, pid=pid)
        self.pause(0.12)
        require(self.property32(window, "_NET_WM_PID") == [pid] and self.client_has_focus(window),
                "SDK main window closed or lost native focus before Ctrl+Q")

    def close(self):
        if not self.display:
            return
        try:
            for code in list(self.keys_down):
                self.xt.XTestFakeKeyEvent(self.display, code, 0, 0)
            for button in list(self.buttons_down):
                self.xt.XTestFakeButtonEvent(self.display, button, 0, 0)
            if self.original_pointer is not None:
                x, y = self.original_pointer
                self.xt.XTestFakeMotionEvent(self.display, self.screen, x, y, 0)
            self.x.XSync(self.display, 0)
            self.record("nativeInputReleased", pointerRestored=self.original_pointer)
        finally:
            self.x.XCloseDisplay(self.display)
            self.x.XSetErrorHandler(self.original_handler)
            self.display = None
