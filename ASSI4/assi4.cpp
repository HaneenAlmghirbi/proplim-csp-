
#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <algorithm>

using namespace std;

// هذا الكلاس يمثل الأماكن المتاحة لكل VM
class Domain {
private:
    vector<int> values;

public:
    Domain() {
        // 0 = Rack A
        // 1 = Rack B
        // 2 = Rack C
        values = {0, 1, 2};
    }

    vector<int> getValues() const {
        return values;
    }
};

// هذا الكلاس يمثل VM واحدة
class Variable {
private:
    string name;
    Domain domain;

public:
    Variable(string variableName) {
        name = variableName;
    }

    string getName() const {
        return name;
    }

    vector<int> getDomain() const {
        return domain.getValues();
    }
};

// هذا كلاس عام لكل القيود
class Constraint {
public:
    virtual bool isSatisfied(const vector<int>& assignment) const = 0;

    virtual ~Constraint() {}
};

// القيد 1: VM1 و VM2 لا يكونان في نفس الرف
class AntiAffinity : public Constraint {
public:
    bool isSatisfied(const vector<int>& assignment) const override {
        // إذا لم يتم تعيين إحدى الآلتين بعد، لا نرفض الحالة
        if (assignment[0] == -1 || assignment[1] == -1) {
            return true;
        }

        return assignment[0] != assignment[1];
    }
};

// القيد 2: VM3 و VM4 لا يكونان معًا في Rack C
class CapacityControl : public Constraint {
public:
    bool isSatisfied(const vector<int>& assignment) const override {
        // ننتظر حتى يتم تعيين VM3 و VM4
        if (assignment[2] == -1 || assignment[3] == -1) {
            return true;
        }

        // إذا كان الاثنان في Rack C فالحالة غير صحيحة
        return !(assignment[2] == 2 && assignment[3] == 2);
    }
};

// القيد 3: VM4 مسموح لها فقط Rack A أو Rack B
class NetworkIsolation : public Constraint {
public:
    bool isSatisfied(const vector<int>& assignment) const override {
        // إذا لم يتم تعيين VM4 بعد
        if (assignment[3] == -1) {
            return true;
        }

        return assignment[3] == 0 || assignment[3] == 1;
    }
};

// هذا الكلاس يجمع المتغيرات والقيود
class CSP {
private:
    vector<Variable> variables;
    vector<Constraint*> constraints;

public:
    CSP(bool anti, bool capacity, bool network) {
        // إنشاء المتغيرات الأربعة
        variables.push_back(Variable("VM1"));
        variables.push_back(Variable("VM2"));
        variables.push_back(Variable("VM3"));
        variables.push_back(Variable("VM4"));

        // نضيف كل قيد حسب تفعيله في ملف الإدخال
        if (anti) {
            constraints.push_back(new AntiAffinity());
        }

        if (capacity) {
            constraints.push_back(new CapacityControl());
        }

        if (network) {
            constraints.push_back(new NetworkIsolation());
        }
    }

    // حذف القيود من الذاكرة
    ~CSP() {
        for (Constraint* constraint : constraints) {
            delete constraint;
        }
    }

    int getVariableCount() const {
        return (int)variables.size();
    }

    string getVariableName(int index) const {
        return variables[index].getName();
    }

    vector<int> getDomain(int index) const {
        return variables[index].getDomain();
    }

    // التأكد من أن جميع القيود لا تزال صحيحة
    bool isConsistent(const vector<int>& assignment) const {
        for (const Constraint* constraint : constraints) {
            if (!constraint->isSatisfied(assignment)) {
                return false;
            }
        }

        return true;
    }
};

// هذا الكلاس يخزن عدد العقد والتراجعات
class SearchMetrics {
public:
    int nodesExplored = 0;
    int backtracks = 0;
};

// هذا الكلاس مسؤول عن حل المسألة
class Solver {
private:
    CSP& csp;
    SearchMetrics metrics;

    // هل تم تعيين قيمة لكل VM؟
    bool isComplete(const vector<int>& assignment) {
        for (int value : assignment) {
            if (value == -1) {
                return false;
            }
        }

        return true;
    }

    // هل يمكن وضع هذه القيمة للمتغير دون كسر القيود؟
    bool isLegal(int variable, int value,
                 const vector<int>& assignment) {
        vector<int> temp = assignment;

        temp[variable] = value;

        return csp.isConsistent(temp);
    }

    // اختيار المتغير التالي
    // إذا MRV غير مفعّل نختار أول VM غير معينة
    // إذا MRV مفعّل نختار VM التي لديها أقل قيم قانونية
    int selectVariable(const vector<int>& assignment,
                       const vector<vector<int>>& domains,
                       bool useMRV) {
        int selected = -1;
        int smallestDomain = 1000000;

        for (int i = 0; i < csp.getVariableCount(); i++) {
            // إذا كانت VM معينة نتجاوزها
            if (assignment[i] != -1) {
                continue;
            }

            // الحل العادي: اختيار أول متغير غير معين
            if (!useMRV) {
                return i;
            }

            int legalCount = 0;

            // حساب عدد القيم القانونية لهذا المتغير
            for (int value : domains[i]) {
                if (isLegal(i, value, assignment)) {
                    legalCount++;
                }
            }

            // نختار المتغير صاحب أقل عدد من القيم
            if (legalCount < smallestDomain) {
                smallestDomain = legalCount;
                selected = i;
            }
        }

        return selected;
    }

    // Forward Checking
    // بعد تعيين VM نحذف القيم غير القانونية من باقي المتغيرات
    bool forwardChecking(vector<vector<int>>& domains,
                         const vector<int>& assignment) {
        for (int i = 0; i < csp.getVariableCount(); i++) {
            // لا نعدل مجال المتغير الذي تم تعيينه
            if (assignment[i] != -1) {
                continue;
            }

            vector<int> remainingValues;

            // نحتفظ فقط بالقيم التي لا تكسر القيود
            for (int value : domains[i]) {
                if (isLegal(i, value, assignment)) {
                    remainingValues.push_back(value);
                }
            }

            // تحديث مجال المتغير
            domains[i] = remainingValues;

            // إذا أصبح المجال فارغًا فلا يوجد حل في هذا الفرع
            if (domains[i].empty()) {
                return false;
            }
        }

        return true;
    }

    // خوارزمية Backtracking بشكل Recursive
    bool backtrack(vector<int>& assignment,
                   vector<vector<int>> domains,
                   bool optimized) {
        // كل دخول لهذه الدالة يمثل عقدة تمت زيارتها
        metrics.nodesExplored++;

        // إذا تم تعيين كل المتغيرات فقد وجدنا الحل
        if (isComplete(assignment)) {
            return true;
        }

        // اختيار VM التي سنعينها الآن
        int variable = selectVariable(
            assignment, domains, optimized
        );

        if (variable == -1) {
            return false;
        }

        // تجربة كل قيمة متاحة في مجال المتغير
        for (int value : domains[variable]) {
            if (!isLegal(variable, value, assignment)) {
                continue;
            }

            // تعيين القيمة للمتغير
            assignment[variable] = value;

            // نسخة من المجالات حتى لا تتأثر الفروع الأخرى
            vector<vector<int>> newDomains = domains;

            bool continueSearch = true;

            // الحل المحسن يستخدم Forward Checking
            if (optimized) {
                continueSearch =
                    forwardChecking(newDomains, assignment);
            }

            // إذا كان الفرع صالحًا نكمل البحث
            if (continueSearch &&
                backtrack(assignment, newDomains, optimized)) {
                return true;
            }

            // إذا فشل الفرع نرجع المتغير غير معين
            assignment[variable] = -1;

            // تسجيل عملية التراجع
            metrics.backtracks++;
        }

        return false;
    }

public:
    Solver(CSP& problem) : csp(problem) {}

    // تشغيل الحل
    bool solve(bool optimized, vector<int>& solution) {
        // تصفير النتائج قبل كل تشغيل
        metrics.nodesExplored = 0;
        metrics.backtracks = 0;

        int count = csp.getVariableCount();

        // -1 تعني أن المتغير لم يتم تعيينه
        vector<int> assignment(count, -1);

        // إنشاء مجال لكل متغير
        vector<vector<int>> domains(count);

        for (int i = 0; i < count; i++) {
            domains[i] = csp.getDomain(i);
        }

        // بدء البحث
        bool result = backtrack(
            assignment, domains, optimized
        );

        // إذا وجدنا حلًا نحفظه
        if (result) {
            solution = assignment;
        }

        return result;
    }

    SearchMetrics getMetrics() const {
        return metrics;
    }
};

// تحويل رقم الرف إلى اسمه
string rackName(int rack) {
    if (rack == 0) {
        return "Rack A";
    }

    if (rack == 1) {
        return "Rack B";
    }

    return "Rack C";
}

int main() {
    // قراءة ملف الإدخال Inpp.txt
    ifstream input("Inpp.txt");

    // كتابة النتائج في Uott.txt
    ofstream output("Uott.txt");

    // التأكد من أن ملف الإدخال موجود
    if (!input.is_open()) {
        cout << "Error: Could not open Inpp.txt\n";
        return 1;
    }

    // التأكد من أن ملف الإخراج تم فتحه
    if (!output.is_open()) {
        cout << "Error: Could not open Uott.txt\n";
        return 1;
    }

    // قراءة محتوى الملف مع تجاهل التعليقات
    vector<string> tokens;
    string line;

    while (getline(input, line)) {
        size_t commentPosition = line.find('#');

        // حذف أي تعليق يبدأ بعلامة #
        if (commentPosition != string::npos) {
            line = line.substr(0, commentPosition);
        }

        istringstream lineStream(line);
        string token;

        // أخذ الكلمات الموجودة في السطر
        while (lineStream >> token) {
            tokens.push_back(token);
        }
    }

    // جمع الكلمات في stream حتى نقرأها بسهولة
    stringstream data;

    for (const string& token : tokens) {
        data << token << " ";
    }

    int vmCount, rackCount, scenarioCount;

    // قراءة عدد المتغيرات والرفوف والتجارب
    if (!(data >> vmCount >> rackCount >> scenarioCount)) {
        output << "Invalid input file.\n";
        return 1;
    }

    // هذه المسألة تتطلب 4 VMs و3 Racks
    if (vmCount != 4 || rackCount != 3) {
        output << "The problem requires 4 VMs and 3 racks.\n";
        return 1;
    }

    output << "Server Farm Workload Allocation\n";
    output << "================================\n";

    // تنفيذ كل تجربة موجودة في ملف الإدخال
    for (int i = 0; i < scenarioCount; i++) {
        string scenarioName;
        int anti, capacity, network;

        // قراءة اسم التجربة وحالة القيود
        if (!(data >> scenarioName >> anti >> capacity >> network)) {
            output << "Invalid scenario data.\n";
            return 1;
        }

        output << "\nScenario: " << scenarioName << "\n";

        output << "Constraints: Anti-Affinity=" << anti
               << ", Capacity Control=" << capacity
               << ", Network Isolation=" << network << "\n";

        // -------------------------------
        // الحل الأول: Backtracking العادي
        // -------------------------------

        CSP naiveCSP(anti, capacity, network);
        Solver naiveSolver(naiveCSP);

        vector<int> naiveSolution;

        bool naiveResult = naiveSolver.solve(
            false, naiveSolution
        );

        SearchMetrics naiveMetrics =
            naiveSolver.getMetrics();

        output << "\n[Naive Backtracking]\n";

        if (naiveResult) {
            output << "Solution:\n";

            for (int j = 0; j < vmCount; j++) {
                output << naiveCSP.getVariableName(j)
                       << " -> "
                       << rackName(naiveSolution[j])
                       << "\n";
            }
        } else {
            output << "No solution found.\n";
        }

        output << "Nodes explored: "
               << naiveMetrics.nodesExplored << "\n";

        output << "Backtracks: "
               << naiveMetrics.backtracks << "\n";

        // ---------------------------------------
        // الحل الثاني: MRV + Forward Checking
        // ---------------------------------------

        CSP optimizedCSP(anti, capacity, network);
        Solver optimizedSolver(optimizedCSP);

        vector<int> optimizedSolution;

        bool optimizedResult = optimizedSolver.solve(
            true, optimizedSolution
        );

        SearchMetrics optimizedMetrics =
            optimizedSolver.getMetrics();

        output << "\n[MRV + Forward Checking]\n";

        if (optimizedResult) {
            output << "Solution:\n";

            for (int j = 0; j < vmCount; j++) {
                output << optimizedCSP.getVariableName(j)
                       << " -> "
                       << rackName(optimizedSolution[j])
                       << "\n";
            }
        } else {
            output << "No solution found.\n";
        }

        output << "Nodes explored: "
               << optimizedMetrics.nodesExplored << "\n";

        output << "Backtracks: "
               << optimizedMetrics.backtracks << "\n";

        output << "--------------------------------\n";
    }

    // إغلاق الملفات بعد الانتهاء
    input.close();
    output.close();

    cout << "Finished. Check Uott.txt\n";

    return 0;
}