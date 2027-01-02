"""For each corner of the coarser man the nearest corner of the finest: near.npz"""
import sys; sys.dont_write_bytecode = True
import numpy as np
from mathutils.kdtree import KDTree
b = np.load("C:/od1_shots/boss/base.npz"); fine = b["male_3"]; t = KDTree(len(fine))
for i, p in enumerate(fine): t.insert(p, i)
t.balance(); q = [t.find(p) for p in b["male_1"]]; print("OM1 far", max(k[2] for k in q)); np.savez("C:/od1_shots/boss/near.npz", i=np.array([k[1] for k in q]))
