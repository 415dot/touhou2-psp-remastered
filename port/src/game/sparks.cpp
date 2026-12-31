#include "world.hpp"

namespace {

constexpr int SPARK_SIZE = 8;
constexpr int AGE_MAX = 48;
constexpr int GRAVITY = 1;
constexpr int COUNT = 64;

}

void World::sparks_init() {
	for (int i = 0; i < COUNT; i++) {
		Spark &spark = sparks[i];
		spark.slot = Slot::FREE;
		spark.angle = random.next15();
		spark.speed = (random.next15() & 63);
		spark.default_sprite = !(i & 1);
	}
}

void World::sparks_add(int left, int top, int speed, int count, bool sprite) {
	for (int i = 0; i < count; i++) {
		// The oldest spark is replaced, whether it is still visible or not.
		Spark &spark = sparks[spark_next];
		spark_next = ((spark_next + 1) % COUNT);
		spark.slot = Slot::ALIVE;
		spark.age = 0;
		spark.x = to_subpixels(left);
		spark.y = to_subpixels(top);
		Vector v;
		if (sprite) {
			spark.sprite = true;
			v = polar(((i << 8) / count), speed);
		} else {
			spark.sprite = spark.default_sprite;
			v = polar(spark.angle, (spark.speed + speed));
		}
		spark.vx = v.x;
		spark.vy = v.y;
	}
}

void World::sparks_update() {
	for (auto &spark : sparks) {
		if (spark.slot != Slot::ALIVE) {
			continue;
		}
		spark.x += spark.vx;
		spark.vx += spark_accel_x;
		spark.y += spark.vy;
		spark.vy += GRAVITY;
		spark.age++;
		const int left = to_pixel(spark.x);
		const int top = to_pixel(spark.y);
		if (
			(left < PLAYFIELD_LEFT) || (left >= (PLAYFIELD_RIGHT - SPARK_SIZE)) ||
			(spark.age > AGE_MAX) ||
			(top >= PLAYFIELD_BOTTOM) || (top <= (PLAYFIELD_TOP - SPARK_SIZE))
		) {
			spark.slot = Slot::REMOVED;
		} else {
			draw.moving(spark.vx, spark.vy);
			const int alpha = (230 - ((spark.age * 200) / AGE_MAX));
			if (spark.sprite) {
				draw.light(
					EFFECT_STAR, (left + 4), (top + 4), 20, 20, rgba(0xFFD8A0, alpha),
					(spark.age << 10)
				);
			} else {
				draw.light(EFFECT_GLOW, left, top, 9, 9, rgba(0xFFC070, alpha));
			}
		}
	}
	draw.still();
}
