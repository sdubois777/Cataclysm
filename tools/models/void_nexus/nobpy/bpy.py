"""Stands in for Blender's `bpy` where a script of the Nexus only counts and draws nothing (`nexus_tables.py`, `hard_n.py`)."""


def __getattr__(name):
    raise AttributeError(name)
