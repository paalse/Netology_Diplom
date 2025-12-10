#include <iostream>
#include <tuple>
#include <pqxx/pqxx>
#ifdef _WIN32
#include <windows.h>
#endif
#include <exception>
#include <string.h>
#include <thread>
#include "../Common/INIparser.h"
#include "../Common/database.h"
#include "indexator.h"

#include <mutex>
#include <condition_variable>
#include <functional>
#include <future>
#include <queue>

class safe_queue {
	std::queue<std::function<void()>> tasks;	//очередь для хранения задач
	std::mutex mutex;							//для реализации блокировки
	std::condition_variable cv;					//для уведомлений
	bool work_done = false;
public:
	int getTaskSize() {
		return tasks.size();
	}
	std::mutex& getMutex() {
		return mutex;
	}
	std::condition_variable& getCond() {
		return cv;
	}
	//Метод push записывает в начало очереди новую задачу.
	//При этом захватывает мьютекс, а после окончания операции нотифицируется условная переменная.
	void push(std::function<void()> task) {
		std::unique_lock<std::mutex> lock(mutex);
        tasks.push(task);
        lock.unlock(); // Unlock before notifying to avoid contention
        cv.notify_one();
	}
	//Метод pop находится в ожидании, пока не придут уведомление на условную переменную.
	//При нотификации условной переменной данные считываются из очереди.
	std::function<void()> pop() {
		std::unique_lock<std::mutex> lock(mutex);
        cv.wait(lock, [this] { return !tasks.empty() || work_done; });

        // If queue is empty and shutdown was signaled, return an empty task
        if (tasks.empty() && work_done) {
            return {}; 
        }

        // Otherwise, return the task
        auto task = tasks.front();
        tasks.pop();
        return task;
	}
	void shutdown() {
        std::unique_lock<std::mutex> lock(mutex);
        work_done = true;
        lock.unlock();
        cv.notify_all(); // Wake up ALL waiting threads so they can check 'work_done'
    }
};

class thread_pool {
	safe_queue task_queue;
	std::vector<std::thread> threads;
public:
	thread_pool(size_t num_threads) {
		for (size_t i = 0; i < num_threads; ++i) {
			threads.emplace_back([this]() {
				while (true) {
					auto task = task_queue.pop(); 
					if (task) task();
					else break; 
				}
			});
		}
	}
	~thread_pool() {
		task_queue.shutdown();

		for (auto& thread : threads) {
			if (thread.joinable()) thread.join(); 
		}
	}

	//Метод submit помещает в очередь очередную задачу.
	//В качестве принимаемого аргумента метод может принимать или объект шаблона std::function, или объект шаблона package_task.
	template <typename Func, typename... Args>
	void submit(Func&& func, Args&&... args) {
		task_queue.push(std::bind(std::forward<Func>(func), std::forward<Args>(args)...));
	}

	//Метод work выбирает из очереди очередную задачи и исполняет ее.
	//Данный метод передается конструктору потоков для исполнения
	void work() {
		while (task_queue.getTaskSize() > 0) {
			auto task = task_queue.pop();
			if (task) task();
			else break; 
		}
	}
};

// Создадим функцию для рекурсивного вызова
static void recursiveMultiTreadIndexator(database& DB, int Depth, std::set<std::string> inLinkSet) {
	if (0 == Depth) return;
	// Определим количество логических процессоров
	int threads_num = std::thread::hardware_concurrency();
	//threads_num = inLinkSet.size() > 100 ? 100 : inLinkSet.size();
	std::cout << "\nNumber of treads: " << threads_num << std::endl;

	std::cout << "\n\t Current recursion level: " << Depth << std::endl;
	std::cout << "\n\t Number of new links of current level: " << inLinkSet.size() << std::endl;

	// Мьютекс для блокировки записи результатов в выходной вектор разными потоками
	std::mutex vectorMutex;

	// Создадим пул потоков
	thread_pool pool(threads_num);

	// Вектор для сбора результатов отдельных потоков
	std::vector<std::set<std::string>> outLinksVector;

	// Счётчик оставшихся для индексации ссылок
	int decrementLinks = inLinkSet.size();
	std::thread T1 = std::thread([&pool, &DB, &inLinkSet, Depth, &outLinksVector, &vectorMutex, &decrementLinks]() mutable {
		for (const auto& newLink : inLinkSet) {
			pool.submit([&DB, newLink, Depth, &outLinksVector, &pool, &vectorMutex, &decrementLinks] {
				std::cout << "\nRecursion = " << Depth << " -> ";
				std::cout << "Left links:  " << decrementLinks << " -> ";
				std::cout << "Task submitted for: " << newLink << std::endl;

				// Получим ссылки, найденные на конкретной странице
				std::set<std::string> result = indexator(DB, newLink);

				// Добавим результы в вектор, в который все потоки складывают свои данные (что с разделением ресурсов)
				// Защитим доступ к outLinksVector с помощью мьютекса
				std::lock_guard<std::mutex> lock(vectorMutex);
				outLinksVector.push_back(result);
				--decrementLinks;
				});
		}
		});
	T1.join(); // Завершения основного потока
	std::thread T2 = std::thread([&pool] {pool.work(); });
	// Подождём. когда выполнятся все потоки для очередного уровня Depth
	T2.join();

	// Сделаем из вектора выходных значений один большой set
	std::set<std::string> outLinksSet;
	for (const auto& vectorIter : outLinksVector) {
		for (const auto& setIter : vectorIter) {
			outLinksSet.insert(setIter);  // Добавляем элементы в выходной set
		}
	}
	recursiveMultiTreadIndexator(DB, Depth - 1, outLinksSet);
}

std::string DBHost;
std::string DBName;
std::string DBLogin;
std::string DBPassword;
int DBPort;

std::string SpiderStarPageURL;
int SpiderDepth;

std::string FinderAddress;
int FinderPort;

int main()
{
	#ifdef _WIN32
	SetConsoleCP(65001);
	SetConsoleOutputCP(65001); //UTF-8
    #endif


	// Прочитаем конфигурацию в файле configuration.ini
	try {
		std::string filePath = "config.ini"; // important for docker
		// std::string filePath = "C:\\_Pavlov\\C++Project\\Netology\\Netology_Diplom\\Common\\config.ini"; // определим путь к исполняемому файлу
		std::cout << filePath << std::endl;

		ParcerINI parser = ParcerINI(filePath);
		// ParcerINI parser = ParcerINI::ParcerINI(filePath);

		DBHost = parser.get_value<std::string>("DataBase.Host");
		DBName = parser.get_value<std::string>("DataBase.Name");
		DBLogin = parser.get_value<std::string>("DataBase.Login");
		DBPassword = parser.get_value<std::string>("DataBase.Password");
		DBPort = parser.get_value<int>("DataBase.Port");

		SpiderStarPageURL = parser.get_value<std::string>("Spider.StartPageURL");
		SpiderDepth = parser.get_value<int>("Spider.Depth");

		FinderAddress = parser.get_value<std::string>("Finder.Address");
		FinderPort = parser.get_value<int>("Finder.Port");

		std::cout << std::endl;
		std::cout << "DBHost: " << DBHost << std::endl;
		std::cout << "DBName: " << DBName << std::endl;
		std::cout << "DBLogin: " << DBLogin << std::endl;
		std::cout << "DBPassword: " << DBPassword << std::endl;
		std::cout << "DBPort: " << DBPort << std::endl;
		std::cout << "SpiderStarPageURL: " << SpiderStarPageURL << std::endl;
		std::cout << "SpiderDepth: " << SpiderDepth << std::endl;
		std::cout << "FinderAddress: " << FinderAddress << std::endl;
		std::cout << "FinderPort: " << FinderPort << std::endl;
	}
	catch (const std::exception& ex) {
		std::string except = ex.what();
		std::cout << "\n" << except;
	}

	// Создадим подключение к базе данных
	database DB;

	try {
		DB.SetConnection(DBHost, DBName, DBLogin, DBPassword, DBPort);
		DB.table_delete();
		DB.table_create();
	}
	catch (const std::exception& ex) {
		std::cout << "Try to create tables in databse\n";
		std::string except = ex.what();
		std::cout << "\n" << except;
	}

	// Индексирование первой страницы 
	std::set<std::string> inLinkSet = indexator(DB, SpiderStarPageURL);
	SpiderDepth--;

	recursiveMultiTreadIndexator(DB, SpiderDepth, inLinkSet);

	DB.CloseConnection();
}