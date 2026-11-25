from __future__ import annotations

import math
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
MESH_DIRECTORY = ROOT / "SimpleGame" / "Assets" / "Characters" / "Humanoid7H" / "Meshes"


def write_mesh(path: Path, vertices: list[tuple[float, float, float]], faces: list[tuple[int, ...]]) -> None:
	lines = ["# BaseProject_SE modular humanoid mesh", "o " + path.stem]

	for x, y, z in vertices:
		lines.append(f"v {x:.6f} {y:.6f} {z:.6f}")

	for face in faces:
		lines.append("f " + " ".join(str(index) for index in face))

	path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def make_box(path: Path, half_x: float, minimum_y: float, maximum_y: float, half_z: float) -> None:
	vertices = [
		(-half_x, minimum_y, -half_z),
		(half_x, minimum_y, -half_z),
		(half_x, maximum_y, -half_z),
		(-half_x, maximum_y, -half_z),
		(-half_x, minimum_y, half_z),
		(half_x, minimum_y, half_z),
		(half_x, maximum_y, half_z),
		(-half_x, maximum_y, half_z),
	]
	faces = [
		(1, 2, 3, 4),
		(5, 8, 7, 6),
		(1, 5, 6, 2),
		(2, 6, 7, 3),
		(3, 7, 8, 4),
		(5, 1, 4, 8),
	]
	write_mesh(path, vertices, faces)


def make_frustum(
	path: Path,
	bottom_half_x: float,
	top_half_x: float,
	height: float,
	bottom_half_z: float,
	top_half_z: float,
) -> None:
	vertices = [
		(-bottom_half_x, 0.0, -bottom_half_z),
		(bottom_half_x, 0.0, -bottom_half_z),
		(top_half_x, height, -top_half_z),
		(-top_half_x, height, -top_half_z),
		(-bottom_half_x, 0.0, bottom_half_z),
		(bottom_half_x, 0.0, bottom_half_z),
		(top_half_x, height, top_half_z),
		(-top_half_x, height, top_half_z),
	]
	faces = [
		(1, 2, 3, 4),
		(5, 8, 7, 6),
		(1, 5, 6, 2),
		(2, 6, 7, 3),
		(3, 7, 8, 4),
		(5, 1, 4, 8),
	]
	write_mesh(path, vertices, faces)


def make_ellipsoid(
	path: Path,
	radius_x: float,
	radius_y: float,
	radius_z: float,
	center_y: float,
	latitude_segments: int = 6,
	longitude_segments: int = 8,
) -> None:
	vertices: list[tuple[float, float, float]] = []
	faces: list[tuple[int, ...]] = []

	for latitude in range(latitude_segments + 1):
		vertical_angle = -math.pi * 0.5 + math.pi * latitude / latitude_segments
		vertical_radius = math.cos(vertical_angle)
		y = center_y + math.sin(vertical_angle) * radius_y

		for longitude in range(longitude_segments):
			horizontal_angle = 2.0 * math.pi * longitude / longitude_segments
			x = math.cos(horizontal_angle) * vertical_radius * radius_x
			z = math.sin(horizontal_angle) * vertical_radius * radius_z
			vertices.append((x, y, z))

	for latitude in range(latitude_segments):
		for longitude in range(longitude_segments):
			next_longitude = (longitude + 1) % longitude_segments
			lower_left = latitude * longitude_segments + longitude + 1
			lower_right = latitude * longitude_segments + next_longitude + 1
			upper_right = (latitude + 1) * longitude_segments + next_longitude + 1
			upper_left = (latitude + 1) * longitude_segments + longitude + 1
			faces.append((lower_left, lower_right, upper_right, upper_left))

	write_mesh(path, vertices, faces)


def generate() -> None:
	MESH_DIRECTORY.mkdir(parents=True, exist_ok=True)

	make_ellipsoid(MESH_DIRECTORY / "head_standard.obj", 0.095, 0.13, 0.090, 0.13)
	make_ellipsoid(MESH_DIRECTORY / "head_angular.obj", 0.090, 0.13, 0.082, 0.13)
	make_ellipsoid(MESH_DIRECTORY / "head_soft.obj", 0.102, 0.128, 0.094, 0.128)
	make_ellipsoid(MESH_DIRECTORY / "hair_cropped.obj", 0.099, 0.085, 0.094, 0.195, 4, 8)
	make_ellipsoid(MESH_DIRECTORY / "hair_short.obj", 0.106, 0.095, 0.099, 0.200, 4, 8)
	make_box(MESH_DIRECTORY / "hair_tied.obj", 0.045, 0.08, 0.20, 0.045)

	make_frustum(MESH_DIRECTORY / "torso_civilian.obj", 0.13, 0.19, 0.44, 0.075, 0.095)
	make_frustum(MESH_DIRECTORY / "torso_guard.obj", 0.15, 0.23, 0.45, 0.090, 0.120)
	make_frustum(MESH_DIRECTORY / "torso_technician.obj", 0.13, 0.18, 0.43, 0.080, 0.090)
	make_frustum(MESH_DIRECTORY / "torso_scout.obj", 0.115, 0.17, 0.43, 0.070, 0.082)
	make_box(MESH_DIRECTORY / "pelvis_standard.obj", 0.135, -0.08, 0.10, 0.080)

	for build, arm_width, leg_width in (
		("slim", 0.043, 0.060),
		("standard", 0.052, 0.072),
		("heavy", 0.065, 0.088),
	):
		make_box(MESH_DIRECTORY / f"upper_arm_{build}.obj", arm_width, -0.28, 0.0, arm_width)
		make_box(MESH_DIRECTORY / f"lower_arm_{build}.obj", arm_width * 0.88, -0.25, 0.0, arm_width * 0.88)
		make_box(MESH_DIRECTORY / f"upper_leg_{build}.obj", leg_width, -0.44, 0.0, leg_width * 0.90)
		make_box(MESH_DIRECTORY / f"lower_leg_{build}.obj", leg_width * 0.82, -0.42, 0.0, leg_width * 0.78)

	make_box(MESH_DIRECTORY / "hand_standard.obj", 0.045, -0.11, 0.0, 0.030)
	make_box(MESH_DIRECTORY / "foot_standard.obj", 0.070, -0.08, 0.02, 0.130)


if __name__ == "__main__":
	generate()
