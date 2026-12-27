# Copyright MidiSurface contributors. Licensed under the Apache License, Version 2.0.
from .MidiSurfaceLiveSet import MidiSurfaceLiveSet


def create_instance(c_instance):
    return MidiSurfaceLiveSet(c_instance)
