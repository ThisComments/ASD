#include <iostream>
#include <vector>
#include <fstream>
#include <string>

/*
Круг кольцевой автогонки имеет длину $S$ километров. Движение происходит только в одном 
направлении. Автогонщик Веттель отрабатывает на тренировке остановку и дозаправку бензином. 
На расстояниях $X_1, X_2, \dots, X_N$ от старта расставлены $N$ канистр бензина. Бензобак в 
состоянии вместить содержимое всех канистр. Болид Веттеля с пустым бензобаком доставляется к 
одной из канистр. После заправки бензином из этой канистры болид начинает движение по кольцу, 
останавливаясь и заправляясь дополнительно у каждой встреченной непустой канистры. Движение по 
кольцу продолжается до тех пор, пока бензобак не опустеет. Известно, что бензина из $i$-й канистры, 
находящейся в точке $X_i$, хватает на $C_i$ километров. Требуется выбрать стартовую канистру так, 
чтобы Веттель смог проехать максимальное расстояние.

Дима Чижов
ПС-21
*/

struct Result
{
	int canisterIndex = 1;
	long long maxDistance = 0;
};

struct WindowState
{
	int right = 0;
	long long fuel = 0;
	long long traveled = 0;
};

std::vector<long long> ReadArray(std::istream& input, const int count)
{
	std::vector<long long> values(count);

	for (int i = 0; i < count; ++i)
	{
		input >> values[i];
	}

	return values;
}

long long CalcSegmentDistance(
	const long long fromPos,
	const long long toPos,
	const long long loopLength,
	const int n)
{
	if (n == 1)
	{
		return loopLength;
	}

	if (toPos >= fromPos)
	{
		return toPos - fromPos;
	}

	return (loopLength - fromPos) + toPos;
}

std::vector<long long> BuildSegmentDistances(
	const long long loopLength,
	const std::vector<long long>& coords)
{
	const int n = static_cast<int>(coords.size());
	std::vector<long long> segDist(n);

	for (int i = 0; i < n; ++i)
	{
		const int next = (i + 1) % n;
		segDist[i] = CalcSegmentDistance(coords[i], coords[next], loopLength, n);
	}

	return segDist;
}

void AdvanceWindow(
	WindowState& window,
	const int left,
	const int n,
	const std::vector<long long>& segDist,
	const std::vector<long long>& fuelAmounts)
{
	while (window.right - left < n - 1 && window.fuel >= segDist[window.right % n])
	{
		const int segIdx = window.right % n;
		const int nextIdx = (window.right + 1) % n;

		window.fuel -= segDist[segIdx];
		window.traveled += segDist[segIdx];
		++window.right;
		window.fuel += fuelAmounts[nextIdx];
	}
}

void ShrinkWindow(
	WindowState& window,
	const int left,
	const int n,
	const std::vector<long long>& segDist,
	const std::vector<long long>& fuelAmounts)
{
	if (window.right == left)
	{
		window.fuel = 0;
		window.traveled = 0;
		return;
	}

	const int leftIdx = left % n;
	window.fuel -= fuelAmounts[leftIdx];
	window.fuel += segDist[leftIdx];
	window.traveled -= segDist[leftIdx];
}

Result SolveRace(
	const long long loopLength,
	const std::vector<long long>& coords,
	const std::vector<long long>& fuelAmounts)
{
	const int n = static_cast<int>(coords.size());
	const std::vector<long long> segDist = BuildSegmentDistances(loopLength, coords);

	Result best;
	WindowState window{ 0, fuelAmounts[0], 0 };

	for (int left = 0; left < n; ++left)
	{
		if (window.right < left)
		{
			window = { left, fuelAmounts[left], 0 };
		}

		AdvanceWindow(window, left, n, segDist, fuelAmounts);

		const long long candidateDist = window.traveled + window.fuel;

		if (candidateDist > best.maxDistance)
		{
			best.maxDistance = candidateDist;
			best.canisterIndex = left + 1;
		}

		ShrinkWindow(window, left, n, segDist, fuelAmounts);
	}

	return best;
}

int main()
{
	std::string filePath;

	while (true)
	{
		std::cout << "File path (or 'exit'): ";
		if (!(std::cin >> filePath) || filePath == "exit")
		{
			break;
		}

		std::ifstream input(filePath);

		int n = 0;
		long long loopLength = 0;
		input >> n >> loopLength;

		const std::vector<long long> coords = ReadArray(input, n);
		const std::vector<long long> fuelAmounts = ReadArray(input, n);

		const Result ans = SolveRace(loopLength, coords, fuelAmounts);
		std::cout << ans.canisterIndex << ' ' << ans.maxDistance << '\n';
	}

	return 0;
}
