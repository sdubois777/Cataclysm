"""Stands in for Blender's `openvdb` where a script of the Nexus only counts and draws nothing."""


def __getattr__(name):
    raise AttributeError(name)
