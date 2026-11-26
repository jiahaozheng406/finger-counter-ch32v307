"""Compatibility entry for the current counter window."""
from counter_window import GestureWindow, APP_ROOT
if __name__ == "__main__":
    from launch import main
    raise SystemExit(main())
