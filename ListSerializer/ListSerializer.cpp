#include <iostream>
#include <fstream>
#include <string>
#include <vector>

struct ListNode {
    ListNode* prev = nullptr;
    ListNode* next = nullptr;
    ListNode* rand = nullptr;
    std::string data;
};

class ListSerializer {
public:

    static void Serialize(ListNode* head, std::ostream& out) {
        std::vector<ListNode*> nodes;
        nodes.reserve(1024);

        // 1) Собираем узлы и временно кладём индекс в prev
        int32_t idx = 0;
        for (ListNode* cur = head; cur; cur = cur->next) {
            nodes.push_back(cur);
            cur->prev = reinterpret_cast<ListNode*>(idx++);
        }

        int32_t count = nodes.size();
        out.write((char*)&count, sizeof(count));

        // 2) Пишем данные
        for (int32_t i = 0; i < count; ++i) {
            ListNode* n = nodes[i];

            int32_t len = n->data.size();
            out.write((char*)&len, sizeof(len));
            if (len > 0)
                out.write(n->data.data(), len);

            int32_t r = -1;
            if (n->rand)
                r = reinterpret_cast<intptr_t>(n->rand->prev);

            out.write((char*)&r, sizeof(r));
        }

        // 3) Восстанавливаем prev
        for (int32_t i = 0; i < count; ++i) {
            nodes[i]->prev = (i > 0 ? nodes[i - 1] : nullptr);
        }
    }


    static void Deserialize(std::istream& in, ListNode*& head) {
        head = nullptr;

        int32_t count = 0;
        in.read((char*)&count, sizeof(count));
        if (!in || count < 0)
            throw std::runtime_error("Invalid node count");

        std::vector<ListNode*> nodes(count);
        std::vector<int32_t> randIndex(count);

        // 1) Читаем узлы и сразу восстанавливаем prev/next
        for (int i = 0; i < count; ++i) {
            nodes[i] = new ListNode();

            int32_t len = 0;
            in.read((char*)&len, sizeof(len));
            if (!in || len < 0)
                throw std::runtime_error("Invalid length");

            nodes[i]->data.resize(len);
            if (len > 0)
                in.read(nodes[i]->data.data(), len);

            in.read((char*)&randIndex[i], sizeof(randIndex[i]));

            if (i > 0) {
                nodes[i]->prev = nodes[i - 1];
                nodes[i - 1]->next = nodes[i];
            }
        }

        // 2) Восстанавливаем rand
        for (int i = 0; i < count; ++i) {
            if (randIndex[i] >= 0)
                nodes[i]->rand = nodes[randIndex[i]];
        }

        head = (count > 0 ? nodes[0] : nullptr);
    }
};

ListNode* buildListFromText(std::istream& in) {
    std::vector<ListNode*> nodes;
    std::vector<int> randIndex;

    nodes.reserve(1024);
    randIndex.reserve(1024);

    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;

        size_t pos = line.rfind(';');
        if (pos == std::string::npos)
            throw std::runtime_error("Invalid line: " + line);

        std::string data = line.substr(0, pos);
        int r = std::strtol(line.c_str() + pos + 1, nullptr, 10);

        ListNode* node = new ListNode();
        node->data = std::move(data);

        if (!nodes.empty()) {
            node->prev = nodes.back();
            nodes.back()->next = node;
        }

        nodes.push_back(node);
        randIndex.push_back(r);
    }

    for (int i = 0; i < (int)nodes.size(); ++i) {
        if (randIndex[i] >= 0)
            nodes[i]->rand = nodes[randIndex[i]];
    }

    return nodes.empty() ? nullptr : nodes[0];
}

void saveListToText(ListNode* head, const std::string& filename) {
    std::ofstream out(filename);
    if (!out) throw std::runtime_error("Cannot open output file");

    std::vector<ListNode*> nodes;
    nodes.reserve(1024);

    for (ListNode* cur = head; cur; cur = cur->next)
        nodes.push_back(cur);

    int n = nodes.size();

    for (int i = 0; i < n; ++i) {
        int r = -1;
        if (nodes[i]->rand) {
            r = std::distance(nodes.begin(),
                std::find(nodes.begin(), nodes.end(), nodes[i]->rand));
        }
        out << nodes[i]->data << ";" << r << "\n";
    }
}

void freeList(ListNode* head) {
    while (head) {
        ListNode* next = head->next;
        delete head;
        head = next;
    }
}

int main() {
    setlocale(LC_ALL, "");

    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);

    std::cout << "Выберите режим:\n";
    std::cout << "1 — сериализация (inlet.in → outlet.out)\n";
    std::cout << "2 — десериализация (outlet.out → deserialize.out)\n";
    std::cout << "> ";

    int mode;
    std::cin >> mode;

    try {
        if (mode == 1) {
            std::ifstream fin("inlet.in");
            if (!fin) throw std::runtime_error("Cannot open inlet.in");

            ListNode* head = buildListFromText(fin);

            std::ofstream fout("outlet.out", std::ios::binary);
            if (!fout) throw std::runtime_error("Cannot open outlet.out");

            ListSerializer::Serialize(head, fout);

            freeList(head);
            std::cout << "Сериализация завершена.\n";
        }
        else if (mode == 2) {
            std::ifstream fin("outlet.out", std::ios::binary);
            if (!fin) throw std::runtime_error("Cannot open outlet.out");

            ListNode* head = nullptr;
            ListSerializer::Deserialize(fin, head);

            saveListToText(head, "deserialize.out");
            freeList(head);

            std::cout << "Десериализация завершена. Файл: deserialize.out\n";
        }
        else {
            std::cout << "Неизвестный режим.\n";
        }
    }
    catch (const std::exception& ex) {
        std::cerr << "Ошибка: " << ex.what() << "\n";
    }

    return 0;
}
