#include <cstring>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>

const int MAX_NAME_LENGTH = 64;
const int MIN_BUCKET_COUNT = 3;
const int INITIAL_EMPTY_BUCKET_COUNT = 11;
const int BUCKET_SIZE_MULTIPLIER = 2;
const long long INVALID_INDEX = -1;
const char PERSON_DELIMITER = '.';
const char TRADE_DELIMITER = ',';
const char* DIRECTORY_FILE_NAME = "directory.bin";
const char* TEST_PEOPLE_FILE_NAME = "test_people.txt";
const char* TEST_TRADES_FILE_NAME = "test_trades.txt";
const char* TEST_DIRECTORY_FILE_NAME = "test_directory.bin";

/*
21. В файле имеется информация о торговых связях предпринимателей в виде 
множества пар (A,B), где A - продавец, а B - покупатель. Общее число предпринимателей 
не ограничено. Часть продавцов являются производителями товаров, а остальные перепродают 
закупленный товар. По новому постановлению, лица, перепродающие товары, объявлены 
спекулянтами. Требуется на основе хеширования сформировать файл-справочник для быстрого 
ответа на вопрос, является ли указанный предприниматель продавцом, покупателем или 
спекулянтом. Обеспечить дополнение и удаление информации (12).
*/

enum EntrepreneurRole
{
	ER_NOT_FOUND,
	ER_NO_TRADES,
	ER_SELLER,
	ER_BUYER,
	ER_SPECULATOR,
};

enum MenuAction
{
	MA_EXIT = 0,
	MA_BUILD_FROM_FILES = 1,
	MA_FIND_BY_ID = 2,
	MA_ADD_ENTREPRENEUR = 3,
	MA_ADD_PAIR = 4,
	MA_DELETE_PAIR = 5,
	MA_DELETE_ENTREPRENEUR = 6,
	MA_DUMP_TABLE = 7,
	MA_TOGGLE_TRACE = 8,
	MA_RUN_COLLISION_TESTS = 9,
};

struct FileHeader
{
	int bucketCount;
	long long freeListHead;
	long long recordCount;
};

struct EntrepreneurRecord
{
	int id;
	char name[MAX_NAME_LENGTH];
	int sellCount;
	int buyCount;
	long long nextIndex;
};

std::string TrimString(const std::string& text)
{
	const std::string whitespaceChars = " \t\r\n";
	const size_t start = text.find_first_not_of(whitespaceChars);
	if (start == std::string::npos)
	{
		return "";
	}
	const size_t end = text.find_last_not_of(whitespaceChars);
	return text.substr(start, end - start + 1);
}

void CopyNameToBuffer(char* destination, const std::string& source)
{
	std::memset(destination, 0, MAX_NAME_LENGTH);
	const size_t maxChars = MAX_NAME_LENGTH - 1;
	const size_t copyLength = source.size() < maxChars ? source.size() : maxChars;
	for (size_t i = 0; i < copyLength; i++)
	{
		destination[i] = source[i];
	}
	destination[copyLength] = '\0';
}

bool IsPrime(int number)
{
	const int firstPrime = 2;
	const int firstOddPrime = 3;
	const int oddStep = 2;

	if (number < firstPrime)
	{
		return false;
	}
	if (number == firstPrime)
	{
		return true;
	}
	if (number % firstPrime == 0)
	{
		return false;
	}

	for (long long i = firstOddPrime; i * i <= number; i += oddStep)
	{
		if (number % i == 0)
		{
			return false;
		}
	}
	return true;
}

int FindNextPrimeGreaterThan(int lowerBound)
{
	int candidate = lowerBound + 1;
	if (candidate < MIN_BUCKET_COUNT)
	{
		candidate = MIN_BUCKET_COUNT;
	}

	while (!IsPrime(candidate))
	{
		candidate++;
	}
	return candidate;
}

int ComputeHash(int id, int bucketCount)
{
	const int remainder = id % bucketCount;
	if (remainder < 0)
	{
		return remainder + bucketCount;
	}
	return remainder;
}

long long GetBucketOffset(int bucketIndex)
{
	return static_cast<long long>(sizeof(FileHeader)) + static_cast<long long>(bucketIndex) * static_cast<long long>(sizeof(long long));
}

long long GetRecordOffset(int bucketCount, long long recordIndex)
{
	const long long tableSize = static_cast<long long>(bucketCount) * static_cast<long long>(sizeof(long long));
	return static_cast<long long>(sizeof(FileHeader)) + tableSize + recordIndex * static_cast<long long>(sizeof(EntrepreneurRecord));
}

void ReadHeader(std::fstream& file, FileHeader& header)
{
	file.clear();
	file.seekg(0, std::ios::beg);
	file.read(reinterpret_cast<char*>(&header), sizeof(FileHeader));
}

void WriteHeader(std::fstream& file, const FileHeader& header)
{
	file.clear();
	file.seekp(0, std::ios::beg);
	file.write(reinterpret_cast<const char*>(&header), sizeof(FileHeader));
}

long long ReadBucketHead(std::fstream& file, int bucketIndex)
{
	long long headIndex = INVALID_INDEX;
	file.clear();
	file.seekg(GetBucketOffset(bucketIndex), std::ios::beg);
	file.read(reinterpret_cast<char*>(&headIndex), sizeof(long long));
	return headIndex;
}

void WriteBucketHead(std::fstream& file, int bucketIndex, long long headIndex)
{
	file.clear();
	file.seekp(GetBucketOffset(bucketIndex), std::ios::beg);
	file.write(reinterpret_cast<const char*>(&headIndex), sizeof(long long));
}

void ReadRecord(std::fstream& file, int bucketCount, long long recordIndex, EntrepreneurRecord& record)
{
	file.clear();
	file.seekg(GetRecordOffset(bucketCount, recordIndex), std::ios::beg);
	file.read(reinterpret_cast<char*>(&record), sizeof(EntrepreneurRecord));
}

void WriteRecord(std::fstream& file, int bucketCount, long long recordIndex, const EntrepreneurRecord& record)
{
	file.clear();
	file.seekp(GetRecordOffset(bucketCount, recordIndex), std::ios::beg);
	file.write(reinterpret_cast<const char*>(&record), sizeof(EntrepreneurRecord));
}

bool InitializeDirectoryFile(std::fstream& file, const char* fileName, int bucketCount)
{
	if (file.is_open())
	{
		file.close();
	}

	std::ofstream createStream(fileName, std::ios::binary | std::ios::trunc);
	if (!createStream.is_open())
	{
		return false;
	}

	FileHeader header = { bucketCount, INVALID_INDEX, 0 };
	createStream.write(reinterpret_cast<const char*>(&header), sizeof(FileHeader));

	for (int i = 0; i < bucketCount; i++)
	{
		createStream.write(reinterpret_cast<const char*>(&INVALID_INDEX), sizeof(long long));
	}
	createStream.close();

	file.open(fileName, std::ios::in | std::ios::out | std::ios::binary);
	return file.is_open();
}

bool OpenOrCreateDirectoryFile(std::fstream& file, const char* fileName, int bucketCount)
{
	file.open(fileName, std::ios::in | std::ios::out | std::ios::binary);
	if (file.is_open())
	{
		return true;
	}
	return InitializeDirectoryFile(file, fileName, bucketCount);
}

long long AllocateRecordSlot(std::fstream& file, FileHeader& header)
{
	if (header.freeListHead != INVALID_INDEX)
	{
		const long long slotIndex = header.freeListHead;
		EntrepreneurRecord recycledRecord = { 0, { 0 }, 0, 0, INVALID_INDEX };
		ReadRecord(file, header.bucketCount, slotIndex, recycledRecord);
		header.freeListHead = recycledRecord.nextIndex;
		WriteHeader(file, header);
		return slotIndex;
	}

	const long long slotIndex = header.recordCount;
	header.recordCount++;
	WriteHeader(file, header);
	return slotIndex;
}

void PushSlotToFreeList(std::fstream& file, FileHeader& header, long long slotIndex)
{
	EntrepreneurRecord emptyRecord = { 0, { 0 }, 0, 0, header.freeListHead };
	WriteRecord(file, header.bucketCount, slotIndex, emptyRecord);
	header.freeListHead = slotIndex;
	WriteHeader(file, header);
}

bool FindRecordInChain(
	std::fstream& file,
	int bucketCount,
	int bucketIndex,
	int id,
	long long& prevIndex,
	long long& currIndex,
	EntrepreneurRecord& foundRecord,
	bool traceEnabled)
{
	prevIndex = INVALID_INDEX;
	currIndex = ReadBucketHead(file, bucketIndex);

	if (traceEnabled)
	{
		std::cout << "[TRACE] Поиск id=" << id << ": hash = " << id << " % " << bucketCount << " = " << bucketIndex << "\n";
		if (currIndex == INVALID_INDEX)
		{
			std::cout << "[TRACE] Бакет " << bucketIndex << " пуст.\n";
		}
	}

	int step = 0;
	while (currIndex != INVALID_INDEX)
	{
		step++;
		ReadRecord(file, bucketCount, currIndex, foundRecord);
		if (foundRecord.id == id)
		{
			if (traceEnabled)
			{
				std::cout << "[TRACE] Шаг " << step << ": слот " << currIndex
					<< " -> id=" << foundRecord.id << " (" << foundRecord.name << ") == " << id << " [НАЙДЕН]\n";
			}
			return true;
		}
		if (traceEnabled)
		{
			std::cout << "[TRACE] Шаг " << step << ": слот " << currIndex
				<< " -> id=" << foundRecord.id << " (" << foundRecord.name << ") != " << id
				<< " (коллизия), переход к nextIndex=" << foundRecord.nextIndex << "\n";
		}
		prevIndex = currIndex;
		currIndex = foundRecord.nextIndex;
	}

	if (traceEnabled && step > 0)
	{
		std::cout << "[TRACE] Конец цепочки (-1): id=" << id << " не найден.\n";
	}
	return false;
}

void UnlinkRecord(
	std::fstream& file,
	FileHeader& header,
	int bucketIndex,
	long long prevIndex,
	long long currIndex,
	long long nextIndex)
{
	if (prevIndex == INVALID_INDEX)
	{
		WriteBucketHead(file, bucketIndex, nextIndex);
	}
	else
	{
		EntrepreneurRecord prevRecord = { 0, { 0 }, 0, 0, INVALID_INDEX };
		ReadRecord(file, header.bucketCount, prevIndex, prevRecord);
		prevRecord.nextIndex = nextIndex;
		WriteRecord(file, header.bucketCount, prevIndex, prevRecord);
	}

	PushSlotToFreeList(file, header, currIndex);
}

bool AddEntrepreneur(std::fstream& file, int id, const std::string& name, bool traceEnabled)
{
	FileHeader header = { 0, INVALID_INDEX, 0 };
	ReadHeader(file, header);

	const int bucketIndex = ComputeHash(id, header.bucketCount);
	long long prevIndex = INVALID_INDEX;
	long long currIndex = INVALID_INDEX;
	EntrepreneurRecord existingRecord = { 0, { 0 }, 0, 0, INVALID_INDEX };

	if (FindRecordInChain(file, header.bucketCount, bucketIndex, id, prevIndex, currIndex, existingRecord, false))
	{
		return false;
	}

	const long long oldBucketHead = ReadBucketHead(file, bucketIndex);
	const long long newSlot = AllocateRecordSlot(file, header);

	EntrepreneurRecord newRecord = { id, { 0 }, 0, 0, oldBucketHead };
	CopyNameToBuffer(newRecord.name, name);

	WriteRecord(file, header.bucketCount, newSlot, newRecord);
	WriteBucketHead(file, bucketIndex, newSlot);

	if (traceEnabled)
	{
		std::cout << "[TRACE] Вставка id=" << id << " (" << newRecord.name << "): hash = "
			<< id << " % " << header.bucketCount << " = " << bucketIndex << ", слот=" << newSlot;
		if (oldBucketHead != INVALID_INDEX)
		{
			std::cout << " [КОЛЛИЗИЯ: добавлен в голову цепочки перед слотом " << oldBucketHead << "]";
		}
		else
		{
			std::cout << " [бакет был пуст]";
		}
		std::cout << "\n";
	}
	return true;
}

bool UpdateEntrepreneurCounts(std::fstream& file, int id, int sellDelta, int buyDelta, bool traceEnabled)
{
	FileHeader header = { 0, INVALID_INDEX, 0 };
	ReadHeader(file, header);

	const int bucketIndex = ComputeHash(id, header.bucketCount);
	long long prevIndex = INVALID_INDEX;
	long long currIndex = INVALID_INDEX;
	EntrepreneurRecord record = { 0, { 0 }, 0, 0, INVALID_INDEX };

	if (!FindRecordInChain(file, header.bucketCount, bucketIndex, id, prevIndex, currIndex, record, traceEnabled))
	{
		return false;
	}

	record.sellCount += sellDelta;
	record.buyCount += buyDelta;

	if (record.sellCount < 0)
	{
		record.sellCount = 0;
	}
	if (record.buyCount < 0)
	{
		record.buyCount = 0;
	}

	WriteRecord(file, header.bucketCount, currIndex, record);
	return true;
}

bool AddTradePair(std::fstream& file, int sellerId, int buyerId, bool traceEnabled)
{
	const bool sellerUpdated = UpdateEntrepreneurCounts(file, sellerId, 1, 0, traceEnabled);
	const bool buyerUpdated = UpdateEntrepreneurCounts(file, buyerId, 0, 1, traceEnabled);
	return sellerUpdated && buyerUpdated;
}

bool DeleteTradePair(std::fstream& file, int sellerId, int buyerId, bool traceEnabled)
{
	const bool sellerUpdated = UpdateEntrepreneurCounts(file, sellerId, -1, 0, traceEnabled);
	const bool buyerUpdated = UpdateEntrepreneurCounts(file, buyerId, 0, -1, traceEnabled);
	return sellerUpdated && buyerUpdated;
}

bool DeleteEntrepreneur(std::fstream& file, int id, bool traceEnabled)
{
	FileHeader header = { 0, INVALID_INDEX, 0 };
	ReadHeader(file, header);

	const int bucketIndex = ComputeHash(id, header.bucketCount);
	long long prevIndex = INVALID_INDEX;
	long long currIndex = INVALID_INDEX;
	EntrepreneurRecord record = { 0, { 0 }, 0, 0, INVALID_INDEX };

	if (!FindRecordInChain(file, header.bucketCount, bucketIndex, id, prevIndex, currIndex, record, traceEnabled))
	{
		return false;
	}

	UnlinkRecord(file, header, bucketIndex, prevIndex, currIndex, record.nextIndex);

	if (traceEnabled)
	{
		std::cout << "[TRACE] Удалён id=" << id << " из бакета " << bucketIndex
			<< ", слот " << currIndex << " добавлен в freeListHead.\n";
	}
	return true;
}

EntrepreneurRole GetRoleFromRecord(const EntrepreneurRecord& record)
{
	if (record.sellCount > 0 && record.buyCount > 0)
	{
		return ER_SPECULATOR;
	}
	if (record.sellCount > 0)
	{
		return ER_SELLER;
	}
	if (record.buyCount > 0)
	{
		return ER_BUYER;
	}
	return ER_NO_TRADES;
}

EntrepreneurRole FindEntrepreneurById(std::fstream& file, int id, EntrepreneurRecord& foundRecord, bool traceEnabled)
{
	FileHeader header = { 0, INVALID_INDEX, 0 };
	ReadHeader(file, header);

	const int bucketIndex = ComputeHash(id, header.bucketCount);
	long long prevIndex = INVALID_INDEX;
	long long currIndex = INVALID_INDEX;

	if (!FindRecordInChain(file, header.bucketCount, bucketIndex, id, prevIndex, currIndex, foundRecord, traceEnabled))
	{
		return ER_NOT_FOUND;
	}
	return GetRoleFromRecord(foundRecord);
}

bool ParsePersonLine(const std::string& rawLine, int& id, std::string& name)
{
	const std::string line = TrimString(rawLine);
	if (line.empty())
	{
		return false;
	}

	const size_t delimiterPos = line.find(PERSON_DELIMITER);
	if (delimiterPos == std::string::npos)
	{
		return false;
	}

	std::istringstream idStream(line.substr(0, delimiterPos));
	if (!(idStream >> id))
	{
		return false;
	}

	name = TrimString(line.substr(delimiterPos + 1));
	return !name.empty();
}

bool ParseTradeLine(const std::string& rawLine, int& sellerId, int& buyerId)
{
	const std::string line = TrimString(rawLine);
	if (line.empty())
	{
		return false;
	}

	const size_t delimiterPos = line.find(TRADE_DELIMITER);
	if (delimiterPos == std::string::npos)
	{
		return false;
	}

	std::istringstream sellerStream(line.substr(0, delimiterPos));
	std::istringstream buyerStream(line.substr(delimiterPos + 1));
	if (!(sellerStream >> sellerId) || !(buyerStream >> buyerId))
	{
		return false;
	}
	return true;
}

int CountPeopleInFile(const std::string& peopleFileName)
{
	std::ifstream inputStream(peopleFileName);
	if (!inputStream.is_open())
	{
		return -1;
	}

	int count = 0;
	std::string line;
	while (std::getline(inputStream, line))
	{
		int id = 0;
		std::string name;
		if (ParsePersonLine(line, id, name))
		{
			count++;
		}
	}
	return count;
}

bool BuildDirectoryFromFiles(
	std::fstream& directoryFile,
	const char* directoryFileName,
	const std::string& peopleFileName,
	const std::string& tradesFileName,
	bool traceEnabled)
{
	const int peopleCount = CountPeopleInFile(peopleFileName);
	if (peopleCount < 0)
	{
		return false;
	}

	const int dynamicBucketCount = FindNextPrimeGreaterThan(BUCKET_SIZE_MULTIPLIER * peopleCount);
	if (!InitializeDirectoryFile(directoryFile, directoryFileName, dynamicBucketCount))
	{
		return false;
	}

	std::cout << "Записей в базе знаний (N): " << peopleCount
		<< ", вычисленный размер таблицы бакетов (> 2N, простое): " << dynamicBucketCount << "\n";

	std::ifstream peopleStream(peopleFileName);
	if (!peopleStream.is_open())
	{
		return false;
	}

	std::string line;
	while (std::getline(peopleStream, line))
	{
		int id = 0;
		std::string name;
		if (ParsePersonLine(line, id, name))
		{
			AddEntrepreneur(directoryFile, id, name, traceEnabled);
		}
	}
	peopleStream.close();

	std::ifstream tradesStream(tradesFileName);
	if (!tradesStream.is_open())
	{
		return false;
	}

	while (std::getline(tradesStream, line))
	{
		int sellerId = 0;
		int buyerId = 0;
		if (ParseTradeLine(line, sellerId, buyerId))
		{
			if (!AddTradePair(directoryFile, sellerId, buyerId, traceEnabled))
			{
				std::cout << "Предупреждение: не найден id из пары " << sellerId << "," << buyerId << "\n";
			}
		}
	}
	tradesStream.close();
	return true;
}

void DumpHashTable(std::fstream& file)
{
	FileHeader header = { 0, INVALID_INDEX, 0 };
	ReadHeader(file, header);

	std::cout << "\n--- Состояние хеш-файла ---\n";
	std::cout << "bucketCount=" << header.bucketCount
		<< ", recordCount=" << header.recordCount
		<< ", freeListHead=" << header.freeListHead << "\n";

	int collisionBucketCount = 0;
	for (int i = 0; i < header.bucketCount; i++)
	{
		long long currIndex = ReadBucketHead(file, i);
		if (currIndex == INVALID_INDEX)
		{
			continue;
		}

		std::cout << "Бакет [" << i << "]: ";
		int chainLength = 0;
		while (currIndex != INVALID_INDEX)
		{
			EntrepreneurRecord record = { 0, { 0 }, 0, 0, INVALID_INDEX };
			ReadRecord(file, header.bucketCount, currIndex, record);
			std::cout << "[слот " << currIndex << "] id=" << record.id
				<< " (" << record.name << ", sell=" << record.sellCount
				<< ", buy=" << record.buyCount << ") -> ";
			currIndex = record.nextIndex;
			chainLength++;
		}
		std::cout << "-1";
		if (chainLength > 1)
		{
			std::cout << "  <-- КОЛЛИЗИЯ (длина цепочки: " << chainLength << ")";
			collisionBucketCount++;
		}
		std::cout << "\n";
	}
	std::cout << "Всего бакетов с коллизиями: " << collisionBucketCount << "\n";
	std::cout << "---------------------------\n";
}

void PrintRole(int id, const EntrepreneurRecord& record, EntrepreneurRole role)
{
	switch (role)
	{
	case ER_SELLER:
		std::cout << id << ". " << record.name << ": продавец (производитель)\n";
		break;
	case ER_BUYER:
		std::cout << id << ". " << record.name << ": покупатель\n";
		break;
	case ER_SPECULATOR:
		std::cout << id << ". " << record.name << ": спекулянт\n";
		break;
	case ER_NO_TRADES:
		std::cout << id << ". " << record.name << ": не участвовал в сделках\n";
		break;
	case ER_NOT_FOUND:
		std::cout << "id=" << id << ": не найден в справочнике\n";
		break;
	}
}

bool CreateCollisionTestFiles()
{
	std::ofstream peopleFile(TEST_PEOPLE_FILE_NAME, std::ios::trunc);
	if (!peopleFile.is_open())
	{
		return false;
	}
	peopleFile << "1. Иванов Иван\n";
	peopleFile << "12. Петров Петр\n";
	peopleFile << "23. Сидоров Сидор\n";
	peopleFile << "4. Кузнецов Олег\n";
	peopleFile << "15. Смирнов Андрей\n";
	peopleFile.close();

	std::ofstream tradesFile(TEST_TRADES_FILE_NAME, std::ios::trunc);
	if (!tradesFile.is_open())
	{
		return false;
	}
	tradesFile << "1,12\n";
	tradesFile << "12,23\n";
	tradesFile << "4,15\n";
	tradesFile.close();
	return true;
}

void CheckAssertion(bool condition, const std::string& description, int& passedCount, int& totalCount)
{
	totalCount++;
	if (condition)
	{
		passedCount++;
		std::cout << "[OK] " << description << "\n";
	}
	else
	{
		std::cout << "[FAIL] " << description << "\n";
	}
}

void RunCollisionTests()
{
	const int expectedBucketCount = 11;
	const int expectedInitialRecords = 5;
	const int idIvanov = 1;
	const int idPetrov = 12;
	const int idSidorov = 23;
	const int idKuznetsov = 4;
	const int idSmirnov = 15;
	const int idNovikov = 34;

	std::cout << "\n=== АВТОТЕСТ ПРОВЕРКИ ОБРАБОТКИ КОЛЛИЗИЙ ===\n";
	if (!CreateCollisionTestFiles())
	{
		std::cout << "Не удалось создать тестовые файлы.\n";
		return;
	}

	std::fstream testFile;
	int passedCount = 0;
	int totalCount = 0;

	const bool buildSuccess = BuildDirectoryFromFiles(
		testFile,
		TEST_DIRECTORY_FILE_NAME,
		TEST_PEOPLE_FILE_NAME,
		TEST_TRADES_FILE_NAME,
		true);
	CheckAssertion(buildSuccess, "Построение тестового справочника из файлов", passedCount, totalCount);

	FileHeader header = { 0, INVALID_INDEX, 0 };
	ReadHeader(testFile, header);
	CheckAssertion(header.bucketCount == expectedBucketCount, "Динамический bucketCount для N=5 равен 11 (ближайшее простое > 10)", passedCount, totalCount);

	DumpHashTable(testFile);

	EntrepreneurRecord rec = { 0, { 0 }, 0, 0, INVALID_INDEX };
	CheckAssertion(FindEntrepreneurById(testFile, idIvanov, rec, true) == ER_SELLER, "Поиск id=1 (хвост цепочки бакета 1): продавец", passedCount, totalCount);
	CheckAssertion(FindEntrepreneurById(testFile, idPetrov, rec, true) == ER_SPECULATOR, "Поиск id=12 (середина цепочки бакета 1): спекулянт", passedCount, totalCount);
	CheckAssertion(FindEntrepreneurById(testFile, idSidorov, rec, true) == ER_BUYER, "Поиск id=23 (голова цепочки бакета 1): покупатель", passedCount, totalCount);
	CheckAssertion(FindEntrepreneurById(testFile, idKuznetsov, rec, true) == ER_SELLER, "Поиск id=4 (хвост цепочки бакета 4): продавец", passedCount, totalCount);
	CheckAssertion(FindEntrepreneurById(testFile, idSmirnov, rec, true) == ER_BUYER, "Поиск id=15 (голова цепочки бакета 4): покупатель", passedCount, totalCount);

	std::cout << "\n--- Тест удаления из середины цепочки коллизий (id=12) ---\n";
	CheckAssertion(DeleteEntrepreneur(testFile, idPetrov, true), "Удаление id=12 из середины цепочки бакета 1", passedCount, totalCount);
	DumpHashTable(testFile);

	CheckAssertion(FindEntrepreneurById(testFile, idPetrov, rec, true) == ER_NOT_FOUND, "Удалённый id=12 больше не находится", passedCount, totalCount);
	CheckAssertion(FindEntrepreneurById(testFile, idIvanov, rec, true) == ER_SELLER, "Цепочка не разорвана: id=1 по-прежнему находится", passedCount, totalCount);
	CheckAssertion(FindEntrepreneurById(testFile, idSidorov, rec, true) == ER_BUYER, "Цепочка не разорвана: id=23 по-прежнему находится", passedCount, totalCount);

	std::cout << "\n--- Тест повторного добавления с коллизией (id=34, 34 % 11 = 1) ---\n";
	CheckAssertion(AddEntrepreneur(testFile, idNovikov, "Новиков Дмитрий", true), "Добавление id=34 в бакет 1", passedCount, totalCount);
	ReadHeader(testFile, header);
	CheckAssertion(header.recordCount == expectedInitialRecords, "Переиспользование слота из freeListHead (recordCount остался 5)", passedCount, totalCount);
	CheckAssertion(FindEntrepreneurById(testFile, idNovikov, rec, true) == ER_NO_TRADES, "Новый id=34 найден со статусом ER_NO_TRADES", passedCount, totalCount);

	std::cout << "\n--- Тест удаления торговой связи (4,15) ---\n";
	CheckAssertion(DeleteTradePair(testFile, idKuznetsov, idSmirnov, true), "Удаление торговой пары 4,15", passedCount, totalCount);
	CheckAssertion(FindEntrepreneurById(testFile, idKuznetsov, rec, false) == ER_NO_TRADES, "После удаления пары id=4 имеет статус ER_NO_TRADES", passedCount, totalCount);
	CheckAssertion(FindEntrepreneurById(testFile, idSmirnov, rec, false) == ER_NO_TRADES, "После удаления пары id=15 имеет статус ER_NO_TRADES", passedCount, totalCount);

	DumpHashTable(testFile);
	testFile.close();

	std::cout << "ИТОГО: пройдено " << passedCount << " из " << totalCount << " проверок.\n";
	std::cout << "============================================\n";
}

void PrintMenu(bool traceEnabled)
{
	std::cout << "\n1. Сформировать справочник (база знаний + файл продаж)\n";
	std::cout << "2. Проверить статус предпринимателя по id\n";
	std::cout << "3. Добавить предпринимателя в справочник\n";
	std::cout << "4. Добавить торговую связь (id_1,id_2)\n";
	std::cout << "5. Удалить торговую связь (id_1,id_2)\n";
	std::cout << "6. Удалить предпринимателя по id\n";
	std::cout << "7. Показать структуру хеш-таблицы (бакеты и коллизии)\n";
	std::cout << "8. Отладочная трассировка (сейчас: " << (traceEnabled ? "ВКЛ" : "ВЫКЛ") << ")\n";
	std::cout << "9. Запустить автотест проверки коллизий\n";
	std::cout << "0. Выход\n";
	std::cout << "Выберите действие: ";
}

void HandleBuildFromFiles(std::fstream& directoryFile, bool traceEnabled)
{
	std::string peopleFileName;
	std::string tradesFileName;
	std::cout << "Введите имя файла базы знаний (формат 'id. Человек'): ";
	std::cin >> peopleFileName;
	std::cout << "Введите имя файла продаж (формат 'id_1,id_2'): ";
	std::cin >> tradesFileName;

	if (BuildDirectoryFromFiles(directoryFile, DIRECTORY_FILE_NAME, peopleFileName, tradesFileName, traceEnabled))
	{
		std::cout << "Справочник успешно сформирован.\n";
	}
	else
	{
		std::cout << "Ошибка при открытии файлов или создании справочника.\n";
	}
}

void HandleFindById(std::fstream& directoryFile, bool traceEnabled)
{
	int id = 0;
	std::cout << "Введите id предпринимателя: ";
	if (!(std::cin >> id))
	{
		return;
	}

	EntrepreneurRecord record = { 0, { 0 }, 0, 0, INVALID_INDEX };
	const EntrepreneurRole role = FindEntrepreneurById(directoryFile, id, record, traceEnabled);
	PrintRole(id, record, role);
}

void HandleAddEntrepreneur(std::fstream& directoryFile, bool traceEnabled)
{
	int id = 0;
	std::cout << "Введите id предпринимателя: ";
	if (!(std::cin >> id))
	{
		return;
	}
	std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');

	std::string name;
	std::cout << "Введите имя предпринимателя: ";
	std::getline(std::cin, name);
	name = TrimString(name);

	if (name.empty())
	{
		std::cout << "Имя не может быть пустым.\n";
		return;
	}

	if (AddEntrepreneur(directoryFile, id, name, traceEnabled))
	{
		std::cout << "Предприниматель добавлен.\n";
	}
	else
	{
		std::cout << "Предприниматель с таким id уже существует.\n";
	}
}

void HandleTradePairAction(std::fstream& directoryFile, bool isAdd, bool traceEnabled)
{
	std::string pairInput;
	std::cout << "Введите пару (id_1,id_2): ";
	std::cin >> pairInput;

	int sellerId = 0;
	int buyerId = 0;
	if (!ParseTradeLine(pairInput, sellerId, buyerId))
	{
		std::cout << "Неверный формат. Ожидается id_1,id_2.\n";
		return;
	}

	const bool success = isAdd
		? AddTradePair(directoryFile, sellerId, buyerId, traceEnabled)
		: DeleteTradePair(directoryFile, sellerId, buyerId, traceEnabled);

	if (success)
	{
		std::cout << (isAdd ? "Связь добавлена.\n" : "Связь удалена.\n");
	}
	else
	{
		std::cout << "Один или оба id не найдены в справочнике.\n";
	}
}

void HandleDeleteEntrepreneur(std::fstream& directoryFile, bool traceEnabled)
{
	int id = 0;
	std::cout << "Введите id предпринимателя для удаления: ";
	if (!(std::cin >> id))
	{
		return;
	}

	if (DeleteEntrepreneur(directoryFile, id, traceEnabled))
	{
		std::cout << "Предприниматель удалён.\n";
	}
	else
	{
		std::cout << "Предприниматель не найден.\n";
	}
}

void RunMenu(std::fstream& directoryFile)
{
	int choice = -1;
	bool traceEnabled = false;

	while (choice != MA_EXIT)
	{
		PrintMenu(traceEnabled);
		if (!(std::cin >> choice))
		{
			break;
		}
		std::cout << std::endl; 
		switch (choice)
		{
		case MA_BUILD_FROM_FILES:
			HandleBuildFromFiles(directoryFile, traceEnabled);
			break;
		case MA_FIND_BY_ID:
			HandleFindById(directoryFile, traceEnabled);
			break;
		case MA_ADD_ENTREPRENEUR:
			HandleAddEntrepreneur(directoryFile, traceEnabled);
			break;
		case MA_ADD_PAIR:
			HandleTradePairAction(directoryFile, true, traceEnabled);
			break;
		case MA_DELETE_PAIR:
			HandleTradePairAction(directoryFile, false, traceEnabled);
			break;
		case MA_DELETE_ENTREPRENEUR:
			HandleDeleteEntrepreneur(directoryFile, traceEnabled);
			break;
		case MA_DUMP_TABLE:
			DumpHashTable(directoryFile);
			break;
		case MA_TOGGLE_TRACE:
			traceEnabled = !traceEnabled;
			std::cout << "Отладочная трассировка " << (traceEnabled ? "включена.\n" : "выключена.\n");
			break;
		case MA_RUN_COLLISION_TESTS:
			RunCollisionTests();
			break;
		case MA_EXIT:
			break;
		default:
			std::cout << "Неизвестная команда.\n";
			break;
		}
	}
}

int main()
{
	std::fstream directoryFile;
	if (!OpenOrCreateDirectoryFile(directoryFile, DIRECTORY_FILE_NAME, INITIAL_EMPTY_BUCKET_COUNT))
	{
		std::cout << "Не удалось открыть файл-справочник.\n";
		return 1;
	}

	RunMenu(directoryFile);
	directoryFile.close();
	return 0;
}