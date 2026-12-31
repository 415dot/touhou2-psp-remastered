// Plays all stages from start to end with the player's own data, if it was
// converted already. A simple bot shoots, dodges and bombs.
#include <cstdio>
#include <cstdlib>
#include <memory>

#include "../src/data_file.hpp"
#include "../src/game/world.hpp"

// Looks a few frames ahead in every direction and picks the safest one.
static uint8_t bot(const World &world) {
	static constexpr uint8_t MOVES[] = {
		0, KEY_LEFT, KEY_RIGHT, KEY_UP, KEY_DOWN, (KEY_LEFT | KEY_UP),
		(KEY_RIGHT | KEY_UP), (KEY_LEFT | KEY_DOWN), (KEY_RIGHT | KEY_DOWN),
	};
	static constexpr int LOOKAHEAD = 24;
	const Player &p = world.player;
	int target_x = 208;
	const bool boss = (
		world.boss_active || (world.midboss_active && (world.data.number != 5))
	);
	if (boss) {
		const int offset = ((((world.data.number == 4) || (world.data.number == 5)) && world.boss_active)
			? 64
			: (((world.data.number == 3) && world.boss_active) ? 32 : 16)
		);
		target_x = (world.boss.x + offset);
	} else {
		for (const auto &enemy : world.enemies) {
			if ((enemy.slot == Slot::ALIVE) && (enemy.y < 250) && !enemy.killed) {
				target_x = enemy.x;
				break;
			}
		}
	}
	long best = 0x7FFFFFFF;
	uint8_t best_keys = 0;
	for (const uint8_t keys : MOVES) {
		long danger = 0;
		int x = p.left, y = p.top;
		for (int t = 1; t <= LOOKAHEAD; t++) {
			const int speed = (t & 1) ? 4 : 5;
			if (t <= 8) {
				x += (((keys & KEY_RIGHT) != 0) - ((keys & KEY_LEFT) != 0)) * speed;
				y += (((keys & KEY_DOWN) != 0) - ((keys & KEY_UP) != 0)) * speed;
			}
			x = (x < 28) ? 28 : ((x > 390) ? 390 : x);
			y = (y < 16) ? 16 : ((y > 344) ? 344 : y);
			const int cx = (x + 16), cy = (y + 24);
			for (const auto &b : world.bullets) {
				if (b.slot != Slot::ALIVE) continue;
				const int half = (b.pellet ? 4 : 8);
				const int dx = std::abs(((b.x + (b.vx * t)) >> 4) + half - cx);
				const int dy = std::abs(((b.y + (b.vy * t)) >> 4) + half - cy);
				if ((dx < 13) && (dy < 15)) danger += (4000 / t);
			}
			for (const auto &e : world.enemies) {
				if (e.slot != Slot::ALIVE) continue;
				if ((std::abs(e.x + (e.vx * t) - x) < 26) &&
					(std::abs(e.y + (e.vy * t) - y) < 26)) danger += (4000 / t);
			}
			for (const auto &l : world.lasers) {
				if ((l.slot == Slot::ALIVE) && (x > (l.x - 30)) && (x < (l.x + 14)) &&
					(y >= l.y)) danger += 400;
			}
		}
		danger = ((danger * 100) + std::abs(x - target_x) + std::abs(y - 330));
		if (danger < best) {
			best = danger;
			best_keys = keys;
		}
	}
	return best_keys;
}

int main(int argc, char **argv) {
	StageData stages[STAGES];
	if (
		(argc < 2) || (data_file::load(argv[1]) != data_file::Status::OK)
	) {
		std::printf("play: skipped, no converted game\n");
		return 0;
	}
	for (int i = 0; i < STAGES; i++) {
		if (!data_file::stage(i, stages[i])) {
			std::printf("play: FAILED, no stage %d\n", (i + 1));
			return 1;
		}
	}
	int failures = 0;
	const int only_rank = ((argc > 2) ? std::atoi(argv[2]) : -1);
	for (int rank = 0; rank < 5; rank++) {
		if ((only_rank >= 0) && (rank != only_rank)) {
			continue;
		}
		const int first_stage = ((rank == 4) ? 5 : 0);
		const int end_stage = ((rank == 4) ? 6 : 5);
		for (unsigned int seed = 1; seed <= 3; seed++) {
			auto world = std::make_unique<World>(
				stages[first_stage], Rank(rank), seed, 0, int(seed - 1)
			);
			for (int stage = first_stage; stage < end_stage; stage++) {
				if (stage != first_stage) {
					world = std::make_unique<World>(stages[stage], seed, *world);
				}
				long frames = 0;
				int most_commands = 0;
				int phases = 0;
				Phase before = world->phase;
				while ((world->phase != Phase::FINISHED) && (frames < 60000)) {
					uint8_t keys = 0;
					if (world->phase == Phase::PLAYING) {
						// The last one never dodges, but bombs now and then.
						keys = ((seed < 3)
							? (bot(*world) | KEY_SHOT)
							: (KEY_SHOT | (((frames % 900) == 0) ? KEY_BOMB : 0))
						);
					} else if (world->phase == Phase::GAME_OVER) {
						world->continue_game();
					} else {
						keys = ((frames & 16) ? KEY_SHOT : 0);
					}
					world->step(keys);
					frames++;
					if (world->draw.count() > most_commands) {
						most_commands = world->draw.count();
					}
					if (world->phase != before) {
						before = world->phase;
						phases++;
					}
				}
				const bool ok = (
					(world->phase == Phase::FINISHED) && (world->palette.tone == 100) &&
					(world->slowdown == 1) && (most_commands < DrawList::CAPACITY)
				);
				failures += !ok;
				std::printf(
					"play: stage %d rank %d shot %c seed %u: %s in %ld frames, score %d0, %d misses, "
					"%d bombs, %d continues, %d point items, bonus %d, "
					"%d draw commands\n",
					(stage + 1), rank, char('A' + (seed - 1)), seed, (ok ? "finished" : "FAILED"), frames, int(world->score),
					world->stage_misses, world->stage_bombs, world->continues_used,
					world->point_items, world->bonus.total, most_commands
				);
			}
		}
	}
	// Mima's second form only comes without continues, which the bot never
	// manages by itself, so it gets endless lives here.
	for (int rank = 0; rank < 4; rank++) {
		if ((only_rank >= 0) && (rank != only_rank)) {
			continue;
		}
		auto world = std::make_unique<World>(stages[4], Rank(rank), 7, 0, (rank % 3));
		long frames = 0;
		bool second_form = false;
		while ((world->phase != Phase::FINISHED) && (frames < 90000)) {
			world->player.lives = 5;
			world->player.power = 80;
			world->player_set_shot_level();
			const uint8_t keys = ((world->phase == Phase::PLAYING)
				? (bot(*world) | KEY_SHOT)
				: ((frames & 16) ? KEY_SHOT : 0)
			);
			world->step(keys);
			second_form |= (world->mima.phase == 9);
			frames++;
		}
		const bool ok = (
			(world->phase == Phase::FINISHED) && second_form && !world->continues_used
		);
		failures += !ok;
		std::printf(
			"play: Mima's second form, rank %d: %s in %ld frames\n",
			rank, (ok ? "finished" : "FAILED"), frames
		);
	}
	return (failures != 0);
}
