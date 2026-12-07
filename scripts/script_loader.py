"""Load a script whose file name is no module name, e.g. bionic-control.py."""
import importlib.util
import sys


def load_script(name, path):
    """The script at `path` run as module `name`, kept in sys.modules;
    one already loaded by that name is shared, as its lock state must be."""
    if name in sys.modules:
        return sys.modules[name]
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    sys.modules[name] = module
    spec.loader.exec_module(module)
    return module
