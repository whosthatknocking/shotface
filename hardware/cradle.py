"""Generate a side-printing, open-ended cradle. All dimensions in mm."""
import argparse
import math
from pathlib import Path
import manifold3d as cad
import numpy as np
import trimesh


def cradle(thickness=16.5, width=44, tilt=18, clearance=0.8):
    if not (10 <= thickness <= 55 and 10 <= width <= 120 and 10 <= tilt <= 30):
        raise ValueError("Check thickness (10–55), width (10–120) and tilt (10–30)")
    angle = math.radians(tilt)
    c, s = math.cos(angle), math.sin(angle)
    gap = thickness + clearance
    if not 0.2 <= clearance <= 2:
        raise ValueError("Use 0.2–2 mm total clearance")
    # Side profile. x points away from the operator and y points up.
    def p(depth, up):
        return [8 + depth*c + up*s, 7 + (gap-depth)*s + up*c]

    heel = p(gap+5, 32)[0] + 17
    outline = [[0,0], [heel,0], [heel,5], p(gap+5,32), p(gap,32), p(gap,0),
               p(0,0), p(0,4), p(-4,4), [0,5]]
    shape = cad.CrossSection(np.array(outline)).offset(-1.4).offset(1.4,quality=32)
    # Round a triangular window, preserving a solid foot and diagonal brace.
    hole = cad.CrossSection(np.array([p(gap+5,1),[heel-8,5],p(gap+5,22)]))
    shape -= hole.offset(-1.7).offset(1.7,quality=32)
    solid = shape.extrude(width)
    mesh = solid.to_mesh()
    part = trimesh.Trimesh(vertices=mesh.vert_properties[:,:3], faces=mesh.tri_verts)
    if not part.is_volume or len(solid.decompose()) != 1:
        raise ValueError("Geometry is not a single printable volume")
    return part


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--thickness",type=float,default=16.5)
    parser.add_argument("--width",type=float,default=44)
    parser.add_argument("--tilt",type=float,default=18)
    parser.add_argument("--clearance",type=float,default=0.8)
    parser.add_argument("--output",type=Path,default=Path(__file__).with_name("core2-cradle.stl"))
    opts = vars(parser.parse_args())
    dest = opts.pop("output")
    part = cradle(**opts)
    part.export(dest)
    print(dest,part.extents.round(1),"mm •",round(part.volume/1000,1),"cm³")
