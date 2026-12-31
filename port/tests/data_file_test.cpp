// Checks that damaged data files are refused instead of crashing the program.
#include <cstdio>
#include <cstring>
#include <vector>

#include "../src/data_file.hpp"

using data_file::Status;

static int failures = 0;

static void check(bool ok, const char *what) {
	if (!ok) {
		std::printf("FAILED: %s\n", what);
		failures++;
	}
}

static Status load_bytes(const std::vector<uint8_t> &bytes) {
	const char *path = "build/data_file_test.dat";
	FILE *file = std::fopen(path, "wb");
	if (!bytes.empty()) {
		std::fwrite(bytes.data(), 1, bytes.size(), file);
	}
	std::fclose(file);
	return data_file::load(path);
}

int main() {
	const uint32_t size = sizeof(data_file::Picture);
	std::vector<uint8_t> good(64 + size);
	const uint32_t header[] = { 5, 1 };
	const uint32_t entry[] = { 64, size };
	std::memcpy(&good[0], "TH02PACK", 8);
	std::memcpy(&good[8], header, 8);
	std::memcpy(&good[16], "title", 5);
	std::memcpy(&good[32], entry, 8);

	check(data_file::load("build/no_such_file") == Status::MISSING, "missing");
	check(load_bytes(good) == Status::OK, "good file");
	check(data_file::picture("title") != nullptr, "picture is found");
	check(data_file::picture("other") == nullptr, "unknown name");

	check(data_file::sheet("title") == nullptr, "picture is not a sheet");
	check(data_file::clip("title") == nullptr, "picture is not a sound");
	StageData stage;
	check(!data_file::stage(stage), "stage is missing");

	auto bad = good;
	bad.pop_back();
	check(load_bytes(bad) == Status::DAMAGED, "cut short");
	check(data_file::picture("title") == nullptr, "nothing left after damage");
	bad = good;
	bad[0] = 'X';
	check(load_bytes(bad) == Status::DAMAGED, "wrong magic");
	bad = good;
	bad[8] = 9;
	check(load_bytes(bad) == Status::DAMAGED, "wrong version");
	bad = good;
	bad[15] = 0xFF;
	check(load_bytes(bad) == Status::DAMAGED, "too many entries");
	bad = good;
	bad[35] = 0xFF;
	check(load_bytes(bad) == Status::DAMAGED, "offset outside the file");
	check(load_bytes({}) == Status::DAMAGED, "empty file");

	std::printf("data_file: %s\n", failures ? "FAILED" : "ok");
	return (failures != 0);
}
