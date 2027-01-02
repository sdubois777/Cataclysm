"""Where the head sits on the giant, and the places where the dead hold it."""
import numpy as np
AT, UP = np.array((0, -27, 452.)), np.radians(33)                                    # its middle, and how far the face looks up
C, S = np.cos(UP), np.sin(UP)
TURN = np.array(((1, 0, 0), (0, C, S), (0, -S, C)))


def world(v):
    return np.asarray(v, float) @ TURN.T + AT


def local(p):
    return (np.asarray(p, float) - AT) @ TURN


ROUND = np.array((43, 47, 50.))                                                      # the head as one egg, for keeping bodies out of it
MIDDLE = np.array((0, 3, -2.))
HELD = [(-37, -10, -36), (37, -8, -35), (-33, 8, -44), (34, 10, -44), (-40, 22, -22), (40, 24, -20)]      # palms: the jaw's corners, below it, below the ears
CROWN = (13, 0, 46)                                                                  # one arm comes from behind over the crown and lies there
