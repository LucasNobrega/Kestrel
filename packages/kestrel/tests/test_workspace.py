import importlib

import pytest


@pytest.mark.parametrize("mod", ["kestrel", "kestrel_sim", "kestrel_replay"])
def test_workspace_packages_import(mod):
    importlib.import_module(mod)


def test_core_extension_matches_cpp():
    import kestrel

    assert kestrel.version() == "0.1.0"
