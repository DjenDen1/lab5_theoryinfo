#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <cstring>
#include <algorithm>
#include <bitset>
#include <iomanip>
#include <cstdint>

using namespace std;

// Структура для хранения LZ77-токенов (смещение, длина, следующий символ)
struct LZ77Token {
    uint16_t offset;    // Смещение (0-4095)
    uint16_t length;    // Длина совпадения (0-15)
    uint8_t next_char;  // Следующий символ
    
    LZ77Token(uint16_t o = 0, uint16_t l = 0, uint8_t c = 0) 
        : offset(o), length(l), next_char(c) {}
};

// Класс для LZ77 сжатия
class LZ77Compressor {
private:
    size_t window_size;    // Размер окна поиска
    size_t lookahead_size; // Размер буфера предпросмотра
    
public:
    LZ77Compressor(size_t window = 4096, size_t lookahead = 15) 
        : window_size(window), lookahead_size(lookahead) {}
    
    // Функция сжатия
    vector<LZ77Token> compress(const vector<uint8_t>& data) {
        vector<LZ77Token> tokens;
        size_t pos = 0;
        size_t data_size = data.size();
        
        while (pos < data_size) {
            size_t search_start = (pos > window_size) ? pos - window_size : 0;
            size_t match_length = 0;
            size_t match_offset = 0;
            
            // Поиск самого длинного совпадения в окне
            for (size_t i = search_start; i < pos; i++) {
                size_t current_length = 0;
                
                // Проверяем совпадения
                while (current_length < lookahead_size &&
                       pos + current_length < data_size &&
                       i + current_length < pos &&
                       data[i + current_length] == data[pos + current_length]) {
                    current_length++;
                }
                
                // Обновляем лучшее совпадение
                if (current_length > match_length) {
                    match_length = current_length;
                    match_offset = pos - i;
                }
            }
            
            // Получаем следующий символ
            uint8_t next_char = 0;
            if (pos + match_length < data_size) {
                next_char = data[pos + match_length];
            }
            
            // Добавляем токен
            tokens.push_back(LZ77Token(match_offset, match_length, next_char));
            
            // Продвигаем позицию
            pos += match_length + 1;
            
            // Прогресс
            if (pos % 1000 == 0) {
                cout << "\rСжатие: " << (pos * 100 / data_size) << "%" << flush;
            }
        }
        
        cout << "\rСжатие: 100% завершено!" << endl;
        return tokens;
    }
    
    // Функция распаковки
    vector<uint8_t> decompress(const vector<LZ77Token>& tokens) {
        vector<uint8_t> output;
        
        for (const auto& token : tokens) {
            if (token.length > 0) {
                // Копируем из ранее декодированных данных
                size_t start_pos = output.size() - token.offset;
                for (size_t i = 0; i < token.length; i++) {
                    output.push_back(output[start_pos + i]);
                }
            }
            
            // Добавляем следующий символ (если он есть)
            if (token.next_char != 0 || (token.length == 0 && token.offset == 0)) {
                output.push_back(token.next_char);
            }
        }
        
        return output;
    }
    
    // Сохранение сжатых данных в файл
    void saveCompressed(const vector<LZ77Token>& tokens, const string& filename) {
        ofstream file(filename, ios::binary);
        if (!file) {
            throw runtime_error("Не удалось открыть файл для записи: " + filename);
        }
        
        // Заголовок: сигнатура и параметры
        const char signature[] = "LZ77";
        file.write(signature, 4);
        
        // Параметры сжатия
        uint32_t window_sz = window_size;
        uint32_t lookahead_sz = lookahead_size;
        file.write(reinterpret_cast<char*>(&window_sz), sizeof(window_sz));
        file.write(reinterpret_cast<char*>(&lookahead_sz), sizeof(lookahead_sz));
        
        // Количество токенов
        uint32_t num_tokens = tokens.size();
        file.write(reinterpret_cast<char*>(&num_tokens), sizeof(num_tokens));
        
        // Запись токенов
        for (const auto& token : tokens) {
            // Упаковываем offset (12 бит) и length (4 бита) в 2 байта
            uint16_t packed = (token.offset << 4) | (token.length & 0x0F);
            file.write(reinterpret_cast<const char*>(&packed), sizeof(packed));
            file.write(reinterpret_cast<const char*>(&token.next_char), sizeof(token.next_char));
        }
        
        file.close();
        cout << "Сжатые данные сохранены в: " << filename << endl;
    }
    
    // Загрузка сжатых данных из файла
    vector<LZ77Token> loadCompressed(const string& filename) {
        ifstream file(filename, ios::binary);
        if (!file) {
            throw runtime_error("Не удалось открыть файл: " + filename);
        }
        
        // Проверка сигнатуры
        char signature[5] = {0};
        file.read(signature, 4);
        if (string(signature) != "LZ77") {
            throw runtime_error("Неверный формат файла: " + filename);
        }
        
        // Чтение параметров
        uint32_t window_sz, lookahead_sz, num_tokens;
        file.read(reinterpret_cast<char*>(&window_sz), sizeof(window_sz));
        file.read(reinterpret_cast<char*>(&lookahead_sz), sizeof(lookahead_sz));
        file.read(reinterpret_cast<char*>(&num_tokens), sizeof(num_tokens));
        
        window_size = window_sz;
        lookahead_size = lookahead_sz;
        
        // Чтение токенов
        vector<LZ77Token> tokens;
        tokens.reserve(num_tokens);
        
        for (uint32_t i = 0; i < num_tokens; i++) {
            uint16_t packed;
            uint8_t next_char;
            
            file.read(reinterpret_cast<char*>(&packed), sizeof(packed));
            file.read(reinterpret_cast<char*>(&next_char), sizeof(next_char));
            
            // Распаковываем offset и length
            uint16_t offset = packed >> 4;
            uint16_t length = packed & 0x0F;
            
            tokens.push_back(LZ77Token(offset, length, next_char));
        }
        
        file.close();
        cout << "Загружено " << tokens.size() << " токенов из файла: " << filename << endl;
        
        return tokens;
    }
};

// Функция для чтения файла в вектор байтов
vector<uint8_t> readFile(const string& filename) {
    ifstream file(filename, ios::binary | ios::ate);
    if (!file) {
        throw runtime_error("Не удалось открыть файл: " + filename);
    }
    
    size_t file_size = file.tellg();
    file.seekg(0, ios::beg);
    
    vector<uint8_t> buffer(file_size);
    file.read(reinterpret_cast<char*>(buffer.data()), file_size);
    file.close();
    
    cout << "Прочитано " << file_size << " байт из файла: " << filename << endl;
    return buffer;
}

// Функция для записи вектора байтов в файл
void writeFile(const vector<uint8_t>& data, const string& filename) {
    ofstream file(filename, ios::binary);
    if (!file) {
        throw runtime_error("Не удалось открыть файл для записи: " + filename);
    }
    
    file.write(reinterpret_cast<const char*>(data.data()), data.size());
    file.close();
    
    cout << "Записано " << data.size() << " байт в файл: " << filename << endl;
}

// Функция для отображения информации о файле
void displayFileInfo(const string& filename) {
    ifstream file(filename, ios::binary | ios::ate);
    if (!file) {
        cout << "Файл не найден: " << filename << endl;
        return;
    }
    
    size_t size = file.tellg();
    file.close();
    
    cout << "Информация о файле: " << filename << endl;
    cout << "Размер: " << size << " байт (" << (size / 1024.0) << " KB)" << endl;
    
    // Проверяем, является ли файл BMP
    if (size >= 2) {
        ifstream check(filename, ios::binary);
        char header[2];
        check.read(header, 2);
        check.close();
        
        if (header[0] == 'B' && header[1] == 'M') {
            cout << "Тип: BMP файл (Windows Bitmap)" << endl;
        }
    }
    
    cout << "------------------------" << endl;
}

// Главное меню программы
void showMenu() {
    cout << "\n========== LZ77 АРХИВАТОР ==========" << endl;
    cout << "1. Сжать файл (архивировать)" << endl;
    cout << "2. Распаковать файл (деархивировать)" << endl;
    cout << "3. Показать информацию о файле" << endl;
    cout << "4. Выход" << endl;
    cout << "=====================================" << endl;
    cout << "Выберите действие (1-4): ";
}

int main() {
    // Установка локали для корректного вывода русских символов
    setlocale(LC_ALL, "Russian");
    
    LZ77Compressor compressor;
    int choice;
    
    while (true) {
        showMenu();
        cin >> choice;
        cin.ignore(); // Очистка буфера ввода
        
        try {
            switch (choice) {
                case 1: { // Сжатие файла
                    string input_file, output_file;
                    size_t window_size;
                    
                    cout << "\n--- СЖАТИЕ ФАЙЛА ---" << endl;
                    cout << "Введите имя исходного файла: ";
                    getline(cin, input_file);
                    
                    cout << "Введите размер окна (по умолчанию 4096, рекомендовано 256-8192): ";
                    string window_input;
                    getline(cin, window_input);
                    
                    if (window_input.empty()) {
                        window_size = 4096;
                    } else {
                        window_size = stoul(window_input);
                        if (window_size < 256 || window_size > 65536) {
                            cout << "Предупреждение: размер окна установлен в 4096 (рекомендуется 256-65536)" << endl;
                            window_size = 4096;
                        }
                    }
                    
                    cout << "Введите имя выходного файла (с расширением .lz77): ";
                    getline(cin, output_file);
                    
                    if (output_file.find(".lz77") == string::npos) {
                        output_file += ".lz77";
                    }
                    
                    // Чтение файла
                    vector<uint8_t> input_data = readFile(input_file);
                    
                    // Настройка компрессора
                    compressor = LZ77Compressor(window_size);
                    
                    // Сжатие
                    cout << "Начинаю сжатие..." << endl;
                    vector<LZ77Token> compressed_tokens = compressor.compress(input_data);
                    
                    // Сохранение
                    compressor.saveCompressed(compressed_tokens, output_file);
                    
                    // Вычисление степени сжатия
                    double compression_ratio = (1.0 - (double)(compressed_tokens.size() * 3) / input_data.size()) * 100;
                    if (compression_ratio < 0) compression_ratio = 0;
                    
                    cout << "\n--- РЕЗУЛЬТАТЫ СЖАТИЯ ---" << endl;
                    cout << "Исходный размер: " << input_data.size() << " байт" << endl;
                    cout << "Размер после сжатия: " << (compressed_tokens.size() * 3) << " байт" << endl;
                    cout << "Степень сжатия: " << fixed << setprecision(2) << compression_ratio << "%" << endl;
                    cout << "Количество токенов: " << compressed_tokens.size() << endl;
                    
                    break;
                }
                
                case 2: { // Распаковка файла
                    string input_file, output_file;
                    
                    cout << "\n--- РАСПАКОВКА ФАЙЛА ---" << endl;
                    cout << "Введите имя сжатого файла (.lz77): ";
                    getline(cin, input_file);
                    
                    cout << "Введите имя выходного файла: ";
                    getline(cin, output_file);
                    
                    // Загрузка сжатых данных
                    vector<LZ77Token> compressed_tokens = compressor.loadCompressed(input_file);
                    
                    // Распаковка
                    cout << "Начинаю распаковку..." << endl;
                    vector<uint8_t> decompressed_data = compressor.decompress(compressed_tokens);
                    
                    // Сохранение распакованных данных
                    writeFile(decompressed_data, output_file);
                    
                    cout << "\n--- РЕЗУЛЬТАТЫ РАСПАКОВКИ ---" << endl;
                    cout << "Распаковано " << decompressed_data.size() << " байт" << endl;
                    
                    break;
                }
                
                case 3: { // Информация о файле
                    string filename;
                    
                    cout << "\n--- ИНФОРМАЦИЯ О ФАЙЛЕ ---" << endl;
                    cout << "Введите имя файла: ";
                    getline(cin, filename);
                    
                    displayFileInfo(filename);
                    break;
                }
                
                case 4: { // Выход
                    cout << "\nЗавершение работы программы. До свидания!" << endl;
                    return 0;
                }
                
                default:
                    cout << "Неверный выбор. Попробуйте снова." << endl;
            }
        }
        catch (const exception& e) {
            cout << "\nОШИБКА: " << e.what() << endl;
        }
        
        cout << "\nНажмите Enter для продолжения...";
        cin.get();
    }
    
    return 0;
}