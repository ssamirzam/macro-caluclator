#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <sstream>
#include <string>
#include <vector>

using namespace std;


const double MAX_GRAMS = 1000000.0; // Input validation, not an array limit.
const string DATA_FILE = "macro_data.txt";
const string TEMP_FILE = DATA_FILE + ".tmp";

struct Macros {
    double protein = 0;
    double fat = 0;
    double carbs = 0;
    double calories = 0;
};

struct Product {
    string name;
    Macros per100;
};

struct Ingredient {
    string productName;
    double grams = 0;
    Macros totals;
};

struct Meal {
    string name;
    vector<Ingredient> ingredients;
    Macros totals;
    double cookedWeight = 0;    // convert macros to grams.
    double remainingWeight = 0; // for file compatibility.
};


struct EatingItem {
    string mealName;
    double portion = 0;
    Macros totals;
};

struct Eating {
    vector<EatingItem> items;
    Macros totals;
};

struct Day {
    string date;
    vector<Eating> eatings;
    bool hasGoal = false;
    Macros goal;
};

vector<Product> products;
vector<Meal> meals;
vector<Day> days;

// Input and macro helper
string trimmed(const string& value) {
    const size_t first = value.find_first_not_of(" \t\r\n");
    if (first == string::npos) return "";
    const size_t last = value.find_last_not_of(" \t\r\n");
    return value.substr(first, last - first + 1);
}

string lowerCase(string value) {        
    for (char& c : value)
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return value;
}

string askName(const string& prompt) {
    while (true) {
        cout << prompt;
        string line;
        if (!getline(cin, line)) exit(0);
        line = trimmed(line);
        if (!line.empty() && line.length() <= 100) return line;
        cout << "Enter a name between 1 and 100 characters.\n";
    }
}

int askInt(const string& prompt, int minimum, int maximum) {
    while (true) {
        cout << prompt;
        string line, extra;
        if (!getline(cin, line)) exit(0);
        istringstream input(line);
        int number;
        if ((input >> number) && !(input >> extra) && number >= minimum && number <= maximum)
            return number;
        cout << "Please enter a whole number from " << minimum << " to " << maximum << ".\n";
    }
}

double askDouble(const string& prompt, double minimum, double maximum, bool inclusiveMin = true) {
    while (true) {
        cout << prompt;
        string line, extra;
        if (!getline(cin, line)) exit(0);
        istringstream input(line);
        double number;
        const bool valid = (input >> number) && !(input >> extra) && isfinite(number) &&
                           (inclusiveMin ? number >= minimum : number > minimum) &&
                           number <= maximum;
        if (valid) return number;
        cout << "Please enter a valid number "
             << (inclusiveMin ? "from " : "greater than ") << minimum
             << " and no more than " << maximum << ".\n";
    }
}


const int PROTEIN_WIDTH = 12;
const int FAT_WIDTH = 9;
const int CARBS_WIDTH = 11;
const int CALORIES_WIDTH = 16;
const int GRAMS_WIDTH = 12;

int tableNameWidth(const string& heading, const vector<string>& labels) {
    size_t width = max<size_t>(20, heading.size() + 2);
    for (const string& label : labels)
        width = max(width, label.size() + 2);
    return static_cast<int>(width);
}

void tableSeparator(int labelWidth, bool withGrams = false) {
    cout << string(static_cast<size_t>(labelWidth + PROTEIN_WIDTH + FAT_WIDTH +
                  CARBS_WIDTH + CALORIES_WIDTH + (withGrams ? GRAMS_WIDTH : 0)), '-') << '\n';
}

void tableHeader(const string& firstHeading, int labelWidth, bool withGrams = false) {
    cout << left << setw(labelWidth) << firstHeading << right;
    if (withGrams) cout << setw(GRAMS_WIDTH) << "Weight (g)";
    cout << setw(PROTEIN_WIDTH) << "Protein (g)"
         << setw(FAT_WIDTH) << "Fat (g)"
         << setw(CARBS_WIDTH) << "Carbs (g)"
         << setw(CALORIES_WIDTH) << "Calories (kcal)" << '\n';
    tableSeparator(labelWidth, withGrams);
}

void tableRow(const string& label, const Macros& macros, int labelWidth,
              bool withGrams = false, double grams = 0) {
    cout << fixed << setprecision(2);
    cout << left << setw(labelWidth) << label << right;
    if (withGrams) cout << setw(GRAMS_WIDTH) << grams;
    cout << setw(PROTEIN_WIDTH) << macros.protein
         << setw(FAT_WIDTH) << macros.fat
         << setw(CARBS_WIDTH) << macros.carbs
         << setw(CALORIES_WIDTH) << macros.calories << '\n';
}

void showMacros(const Macros& macros, const string& rowLabel = "Values") {
    const int width = tableNameWidth("", {rowLabel});
    tableHeader("", width);
    tableRow(rowLabel, macros, width);
    tableSeparator(width);
}

Macros scaled(const Macros& values, double factor) {
    return {values.protein * factor, values.fat * factor,
            values.carbs * factor, values.calories * factor};
}

void addMacros(Macros& target, const Macros& other) {
    target.protein += other.protein;
    target.fat += other.fat;
    target.carbs += other.carbs;
    target.calories += other.calories;
}

double macroByChoice(const Macros& values, int choice) {
    switch (choice) {
        case 1: return values.protein;
        case 2: return values.fat;
        case 3: return values.carbs;
        default: return values.calories;
    }
}

string macroLabel(int choice) {
    switch (choice) {
        case 1: return "protein (g)";
        case 2: return "fat (g)";
        case 3: return "carbs (g)";
        default: return "calories (kcal)";
    }
}

string todayDate() {
    time_t now = time(nullptr);
    tm* local = localtime(&now);
    if (!local) return "unknown-date";
    ostringstream out;
    out << put_time(local, "%Y-%m-%d");
    return out.str();
}

Day* findDay(const string& date) {
    for (Day& day : days)
        if (day.date == date) return &day;
    return nullptr;
}

bool duplicateProduct(const string& name) {
    for (const Product& product : products)
        if (lowerCase(product.name) == lowerCase(name)) return true;
    return false;
}

bool duplicateMeal(const string& name) {
    for (const Meal& meal : meals)
        if (lowerCase(meal.name) == lowerCase(name)) return true;
    return false;
}

// Saving and loading --------------------------------------------------------------------------------------------------------------------------

void writeMacros(ostream& out, const Macros& macros) {
    out << macros.protein << ' ' << macros.fat << ' '
        << macros.carbs << ' ' << macros.calories;
}

bool readMacros(istream& in, Macros& macros) {
    if (!(in >> macros.protein >> macros.fat >> macros.carbs >> macros.calories)) return false;
    return isfinite(macros.protein) && isfinite(macros.fat) &&
           isfinite(macros.carbs) && isfinite(macros.calories) &&
           macros.protein >= 0 && macros.fat >= 0 &&
           macros.carbs >= 0 && macros.calories >= 0;
}

bool saveData() {
    ofstream out(TEMP_FILE);
    if (!out) {
        cerr << "Error: cannot open " << DATA_FILE << " for writing.\n";
        return false;
    }
    out << setprecision(17);
    out << products.size() << '\n';
    for (const Product& product : products) {
        out << quoted(product.name) << ' ';
        writeMacros(out, product.per100);
        out << '\n';
    }
    out << meals.size() << '\n';
    for (const Meal& meal : meals) {
        out << quoted(meal.name) << ' ';
        writeMacros(out, meal.totals);
        out << ' ' << meal.cookedWeight << ' ' << meal.remainingWeight
            << ' ' << meal.ingredients.size() << '\n';
        for (const Ingredient& ingredient : meal.ingredients) {
            out << quoted(ingredient.productName) << ' ' << ingredient.grams << ' ';
            writeMacros(out, ingredient.totals);
            out << '\n';
        }
    }
    out << days.size() << '\n';
    for (const Day& day : days) {
        out << quoted(day.date) << ' ' << day.eatings.size()
            << ' ' << (day.hasGoal ? 1 : 0) << '\n';
        if (day.hasGoal) {
            writeMacros(out, day.goal);
            out << '\n';
        }
        for (const Eating& eating : day.eatings) {
            out << eating.items.size() << '\n';
            for (const EatingItem& item : eating.items) {
                out << quoted(item.mealName) << ' ' << item.portion << ' ';
                writeMacros(out, item.totals);
                out << '\n';
            }
        }
    }
    out.close();
    if (!out) {
        cerr << "Error: could not finish saving " << DATA_FILE << ".\n";
        return false;
    }
    remove(DATA_FILE.c_str());   // needed on Windows
    if (rename(TEMP_FILE.c_str(), DATA_FILE.c_str()) != 0) {
        cerr << "Error: could not replace " << DATA_FILE << ".\n";
        return false;
    }
    return true;
}

bool loadData() {
    ifstream in(DATA_FILE);
    if (!in) return true; // First launch- no saved data yet.

    int count;

    
    vector<Product> loadedProducts;
    vector<Meal> loadedMeals;
    vector<Day> loadedDays;

    if (!(in >> count) || count < 0) return false;
    for (int i = 0; i < count; ++i) {
        Product product;
        if (!(in >> quoted(product.name)) || !readMacros(in, product.per100)) return false;
        loadedProducts.push_back(product);
    }
    if (!(in >> count) || count < 0) return false;
    for (int i = 0; i < count; ++i) {
        Meal meal;
        int ingredientCount;
        if (!(in >> quoted(meal.name)) || !readMacros(in, meal.totals) ||
            !(in >> meal.cookedWeight >> meal.remainingWeight >> ingredientCount) ||
            !isfinite(meal.cookedWeight) || !isfinite(meal.remainingWeight) ||
            meal.cookedWeight < 0 || meal.cookedWeight > MAX_GRAMS ||
            meal.remainingWeight < 0 || meal.remainingWeight > meal.cookedWeight ||
            ingredientCount < 1) return false;
        for (int j = 0; j < ingredientCount; ++j) {
            Ingredient ingredient;
            if (!(in >> quoted(ingredient.productName) >> ingredient.grams) ||
                !isfinite(ingredient.grams) || ingredient.grams <= 0 ||
                !readMacros(in, ingredient.totals)) return false;
            meal.ingredients.push_back(ingredient);
        }
        loadedMeals.push_back(move(meal));
    }
    if (!(in >> count) || count < 0) return false;
    for (int i = 0; i < count; ++i) {
        Day day;
        int eatingCount;
        if (!(in >> quoted(day.date) >> eatingCount) || eatingCount < 0) return false;
        int goalFlag;
        if (!(in >> goalFlag) || (goalFlag != 0 && goalFlag != 1)) return false;
        day.hasGoal = (goalFlag == 1);
        if (day.hasGoal && !readMacros(in, day.goal)) return false;
        for (int j = 0; j < eatingCount; ++j) {
            Eating eating;
            int itemCount;
            if (!(in >> itemCount) || itemCount < 1) return false;
            for (int k = 0; k < itemCount; ++k) {
                EatingItem item;
                if (!(in >> quoted(item.mealName) >> item.portion) ||
                    !isfinite(item.portion) || item.portion < 0 ||
                    !readMacros(in, item.totals)) return false;
                eating.items.push_back(item);
                addMacros(eating.totals, item.totals);
            }
            day.eatings.push_back(move(eating));
        }
        loadedDays.push_back(move(day));
    }

    products = move(loadedProducts);
    meals = move(loadedMeals);
    days = move(loadedDays);
    return true;
}

void saveAndNotify() {
    if (!saveData())
        cout << "WARNING: The change is in memory but was not saved to disk.\n";
}

//Products --------------------------------------------------------------------------------------------------------------------------------------
void printProducts() {
    cout << "\n========== SAVED PRODUCTS (PER 100 G) ==========\n";
    if (products.empty()) {
        cout << "No products added yet.\n";
        return;
    }
    vector<string> names;
    for (size_t i = 0; i < products.size(); ++i)
        names.push_back(to_string(i + 1) + ". " + products[i].name);
    int width = tableNameWidth("Product", names);
    tableHeader("Product", width);
    for (size_t i = 0; i < products.size(); ++i)
        tableRow(names[i], products[i].per100, width);
    tableSeparator(width);
}

void addProduct() {
    cout << "\n========== ADD PRODUCT ==========\n";
    string name = askName("Product name: ");
    if (duplicateProduct(name)) {
        cout << "A product with this name already exists.\n";
        return;
    }
    Macros nutrition;
    nutrition.protein = askDouble("Protein per 100 g: ", 0, 100);
    nutrition.fat = askDouble("Fat per 100 g: ", 0, 100);
    nutrition.carbs = askDouble("Carbs per 100 g: ", 0, 100);
    nutrition.calories = askDouble("Calories per 100 g: ", 0, 1000);
    products.push_back({name, nutrition});
    saveAndNotify();
    cout << "Product saved!\n";
}

// Recalculate cached ingredient totals for all saved recipes when a product is renamed or its macros are corrected. Previously logged eatings remain
// snapshots of what was recorded at the time.
void propagateProductEdit(const string& previousName, const Product& product) {
    int updatedMeals = 0;
    for (Meal& meal : meals) {
        bool changed = false;
        for (Ingredient& ingredient : meal.ingredients) {
            if (lowerCase(ingredient.productName) == lowerCase(previousName)) {
                ingredient.productName = product.name;
                ingredient.totals = scaled(product.per100, ingredient.grams / 100.0);
                changed = true;
            }
        }
        if (changed) {
            meal.totals = {};
            for (const Ingredient& ingredient : meal.ingredients)
                addMacros(meal.totals, ingredient.totals);
            ++updatedMeals;
        }
    }
    saveAndNotify();
    cout << "Product updated. " << updatedMeals << " saved meal(s) updated too.\n";
    cout << "Previously recorded eatings have not been changed.\n";
}

void editProduct(Product& product) {
    while (true) {
        cout << "\n========== EDIT PRODUCT: " << product.name << " ==========\n";
        cout << "Current macros per 100 g:\n";
        showMacros(product.per100, "PER 100 G");
        cout << "1. Rename Product\n"
             << "2. Edit Protein\n"
             << "3. Edit Fat\n"
             << "4. Edit Carbs\n"
             << "5. Edit Calories\n"
             << "6. Edit All Macros\n"
             << "7. Go Back\n";
        int choice = askInt("Choose: ", 1, 7);
        if (choice == 7) return;

        string previousName = product.name;
        if (choice == 1) {
            string name = askName("New product name: ");
            if (lowerCase(name) != lowerCase(product.name) && duplicateProduct(name)) {
                cout << "A different product already has that name.\n";
                continue;
            }
            product.name = name;
        } else if (choice == 2 || choice == 6) {
            product.per100.protein = askDouble("Protein per 100 g: ", 0, 100);
        }
        if (choice == 3 || choice == 6)
            product.per100.fat = askDouble("Fat per 100 g: ", 0, 100);
        if (choice == 4 || choice == 6)
            product.per100.carbs = askDouble("Carbs per 100 g: ", 0, 100);
        if (choice == 5 || choice == 6)
            product.per100.calories = askDouble("Calories per 100 g: ", 0, 1000);

        propagateProductEdit(previousName, product);
    }
}

void savedProducts() {
    while (true) {
        printProducts();
        if (products.empty()) return;
        cout << "0. Go Back\n";
        int choice = askInt("Select product: ", 0, static_cast<int>(products.size()));
        if (choice == 0) return;
        const size_t index = static_cast<size_t>(choice - 1);
        cout << "\n========== PRODUCT: " << products[index].name << " ==========\n"
             << "1. Edit Product\n"
             << "2. Delete Product\n"
             << "3. Go Back\n";
        int action = askInt("Choose: ", 1, 3);
        if (action == 1) {
            editProduct(products[index]);
        } else if (action == 2) {
            const string name = products[index].name;
            int usedIn = 0;
            for (const Meal& meal : meals)
                for (const Ingredient& ingredient : meal.ingredients)
                    if (lowerCase(ingredient.productName) == lowerCase(name)) {
                        ++usedIn;
                        break;
                    }

            cout << "Delete product '" << name << "'?\n";
            if (usedIn > 0)
                cout << "It is used in " << usedIn << " saved meal(s). Those meals keep "
                     << "their ingredient and macro values.\n";
            cout << "1. Yes, Delete\n2. Cancel\n";
            if (askInt("Choose: ", 1, 2) != 1) continue;
            products.erase(products.begin() + static_cast<vector<Product>::difference_type>(index));
            saveAndNotify();
            cout << "Product deleted. Saved meals and historical eatings are unchanged.\n";
        }
    }
}

// Calculate how much of a single product is needed to reach a chosen macro.
// The per-100-g values must be for the RAW product if raw weight is desired.
// This calculation does not record an eating or deduct from any cooked meal.
void calculateRawPortion() {
    if (products.empty()) {
        cout << "Add a product first to calculate a raw portion.\n";
        return;
    }

    while (true) {
        printProducts();
        cout << "0. Go Back\n";
        const int selected = askInt("Select product: ", 0, static_cast<int>(products.size()));
        if (selected == 0) return;
        const Product& product = products[static_cast<size_t>(selected - 1)];

        while (true) {
            cout << "\n========== CALCULATE RAW PORTION: " << product.name << " ==========\n"
                 << "1. Protein\n"
                 << "2. Fat\n"
                 << "3. Carbs\n"
                 << "4. Calories\n"
                 << "5. Select Another Product\n";
            const int choice = askInt("Calculate by: ", 1, 5);
            if (choice == 5) break;

            const double per100 = macroByChoice(product.per100, choice);
            if (per100 <= 0) {
                cout << "This product contains no " << macroLabel(choice)
                     << " per 100 g. Choose another macro.\n";
                continue;
            }

            // Respect the existing weight input validation limit.
            const double maximumTarget = per100 * MAX_GRAMS / 100.0;
            const double target = askDouble("Enter target " + macroLabel(choice) + ": ",
                                            0, maximumTarget, false);
            const double grams = 100.0 * target / per100;
            const Macros portion = scaled(product.per100, grams / 100.0);

            cout << "\n========== RAW PORTION RESULT ==========\n";
            const int width = tableNameWidth("Product", {product.name});
            tableHeader("Product", width, true);
            tableRow(product.name, portion, width, true, grams);
            tableSeparator(width, true);
            cout << "You need " << grams << " g of " << product.name
                 << " to get " << target << " " << macroLabel(choice) << ".\n";
            cout << "Note: Weight is raw only if this product's per-100-g values are raw.\n";
            cout << "This is a calculation only; it is not added to today's eatings.\n";
            cout << "1. Calculate Again (Same Product)\n"
                 << "2. Select Another Product\n"
                 << "3. Go Back to Products Menu\n";
            const int next = askInt("Choose: ", 1, 3);
            if (next == 3) return;
            if (next == 2) break;
        }
    }
}

void productsMenu() {
    while (true) {
        cout << "\n========== PRODUCTS MENU ==========\n"
             << "1. Add New Product\n"
             << "2. Saved Products (Edit/Delete)\n"
             << "3. Calculate Raw Portion\n"
             << "4. Go Back\n";
        switch (askInt("Choose: ", 1, 4)) {
            case 1: addProduct(); break;
            case 2: savedProducts(); break;
            case 3: calculateRawPortion(); break;
            case 4: return;
        }
    }
}

// ---------- Meals ----------
void printMealSummary(const Meal& meal) {
    cout << "\n========== " << meal.name << " ==========\n";
    vector<string> ingredientNames = {"TOTAL RECIPE"};
    double rawGrams = 0;
    for (const Ingredient& ingredient : meal.ingredients) {
        ingredientNames.push_back(ingredient.productName);
        rawGrams += ingredient.grams;
    }
    int width = tableNameWidth("Ingredient", ingredientNames);
    tableHeader("Ingredient", width, true);
    for (const Ingredient& ingredient : meal.ingredients)
        tableRow(ingredient.productName, ingredient.totals, width, true, ingredient.grams);
    tableSeparator(width, true);
    tableRow("TOTAL RECIPE", meal.totals, width, true, rawGrams);
    tableSeparator(width, true);
    if (meal.cookedWeight > 0) {
        cout << "Cooked weight: " << meal.cookedWeight << " g\n";
    } else {
        cout << "Cooked weight: Not entered\n";
    }
}

void createNewMeal() {
    if (products.empty()) {
        cout << "Add at least one product first.\n";
        return;
    }
    cout << "\n========== CREATE NEW MEAL ==========\n";
    string name = askName("Meal name: ");
    if (duplicateMeal(name)) {
        cout << "A meal with this name already exists.\n";
        return;
    }
    Meal newMeal;
    newMeal.name = name;
    while (true) {
        printProducts();
        cout << "0. Finish meal\n";
        int productChoice = askInt("Choose a product: ", 0, static_cast<int>(products.size()));
        if (productChoice == 0) break;

        const Product& product = products[productChoice - 1];
        double grams = askDouble("How many grams of " + product.name + "? ", 0, MAX_GRAMS, false);
        Ingredient ingredient;
        ingredient.productName = product.name;
        ingredient.grams = grams;
        ingredient.totals = scaled(product.per100, grams / 100.0);
        addMacros(newMeal.totals, ingredient.totals);
        newMeal.ingredients.push_back(ingredient);
        cout << "Added " << grams << " g of " << product.name << ".\n";
    }
    if (newMeal.ingredients.empty()) {
        cout << "Meal canceled (no ingredients).\n";
        return;
    }
    meals.push_back(move(newMeal));
    saveAndNotify();
    printMealSummary(meals.back());
    cout << "Meal saved! Enter cooked weight later from Saved Meals.\n";
}

void recalculateMeal(Meal& meal) {
    meal.totals = {};
    for (const Ingredient& ingredient : meal.ingredients)
        addMacros(meal.totals, ingredient.totals);
}

void printIngredientChoices(const Meal& meal) {
    for (size_t i = 0; i < meal.ingredients.size(); ++i) {
        const Ingredient& ingredient = meal.ingredients[i];
        cout << (i + 1) << ". " << ingredient.productName
             << " - " << ingredient.grams << " g\n";
    }
}


bool confirmIngredientChange(const Meal& meal) {
    if (meal.cookedWeight == 0) return true;
    cout << "WARNING: Editing ingredients will clear the cooked weight of this meal.\n "
         << "Previous eating history will stay unchanged.\n";
    return askInt("1. Continue\n2. Cancel\nChoose: ", 1, 2) == 1;
}

void finishIngredientChange(Meal& meal) {
    recalculateMeal(meal);
    meal.cookedWeight = 0;
    meal.remainingWeight = 0;
    saveAndNotify();
    cout << "Meal updated! Enter cooked weight again in Saved Meals before eating it.\n";
}

void editMeal(Meal& meal) {
    while (true) {
        printMealSummary(meal);
        cout << "\n========== EDIT MEAL ==========\n"
             << "1. Rename Meal\n"
             << "2. Add Ingredient\n"
             << "3. Change Ingredient Grams\n"
             << "4. Replace Ingredient Product\n"
             << "5. Remove Ingredient\n"
             << "6. Go Back\n";
        int choice = askInt("Choose: ", 1, 6);
        if (choice == 6) return;

        if (choice == 1) {
            string name = askName("New meal name: ");
            if (lowerCase(name) != lowerCase(meal.name) && duplicateMeal(name)) {
                cout << "A different meal already has that name.\n";
                continue;
            }
            meal.name = name;
            saveAndNotify();
            cout << "Meal renamed. Previous eating records keep their original names.\n";
        } else if (choice == 2) {
            if (products.empty()) {
                cout << "Add a product before editing the ingredients.\n";
                continue;
            }
            printProducts();
            cout << "0. Cancel\n";
            int productChoice = askInt("Select product to add: ", 0,
                                       static_cast<int>(products.size()));
            if (productChoice == 0) continue;
            const Product& product = products[productChoice - 1];
            double grams = askDouble("Grams to add: ", 0, MAX_GRAMS, false);
            if (!confirmIngredientChange(meal)) continue;
            meal.ingredients.push_back({product.name, grams,
                                        scaled(product.per100, grams / 100.0)});
            finishIngredientChange(meal);
        } else {
            printIngredientChoices(meal);
            cout << "0. Cancel\n";
            int index = askInt("Choose ingredient: ", 0,
                               static_cast<int>(meal.ingredients.size()));
            if (index == 0) continue;
            Ingredient& ingredient = meal.ingredients[index - 1];
            if (choice == 3) {
                double grams = askDouble("New grams: ", 0, MAX_GRAMS, false);
                if (grams == ingredient.grams) {
                    cout << "Weight unchanged.\n";
                    continue;
                }
                if (!confirmIngredientChange(meal)) continue;
                // Works even if the product was deleted: scale the stored totals.
                ingredient.totals = scaled(ingredient.totals, grams / ingredient.grams);
                ingredient.grams = grams;
                finishIngredientChange(meal);
            } else if (choice == 4) {
                printProducts();
                cout << "0. Cancel\n";
                int productChoice = askInt("Replacement product: ", 0,
                                           static_cast<int>(products.size()));
                if (productChoice == 0) continue;
                const Product& product = products[productChoice - 1];
                if (lowerCase(product.name) == lowerCase(ingredient.productName)) {
                    cout << "Product unchanged.\n";
                    continue;
                }
                if (!confirmIngredientChange(meal)) continue;
                ingredient.productName = product.name;
                ingredient.totals = scaled(product.per100, ingredient.grams / 100.0);
                finishIngredientChange(meal);
            } else if (choice == 5) {
                if (meal.ingredients.size() == 1) {
                    cout << "Cannot remove the last ingredient from a meal.\n";
                    continue;
                }
                if (!confirmIngredientChange(meal)) continue;
                meal.ingredients.erase(meal.ingredients.begin() + (index - 1));
                finishIngredientChange(meal);
            }
        }
    }
}

void savedMeals() {
    while (true) {
        cout << "\n========== SAVED MEALS ==========\n";
        if (meals.empty()) {
            cout << "No meals saved yet.\n";
            return;
        }
        for (size_t i = 0; i < meals.size(); ++i) {
            cout << (i + 1) << ". " << meals[i].name;
            if (meals[i].cookedWeight == 0) cout << " [Cooked weight not entered]";
            else cout << " [Cooked weight: " << meals[i].cookedWeight << " g]";
            cout << '\n';
        }
        cout << "0. Go Back\n";
        int choice = askInt("Choose meal: ", 0, static_cast<int>(meals.size()));
        if (choice == 0) return;
        Meal& meal = meals[choice - 1];
        printMealSummary(meal);

        if (meal.cookedWeight == 0) {
            cout << "1. Enter Cooked Weight\n"
                 << "2. Edit Meal\n"
                 << "3. Delete Meal\n"
                 << "4. Go Back\n";
            int action = askInt("Choose: ", 1, 4);
            if (action == 1) {
                meal.cookedWeight = askDouble("Cooked meal weight (g): ", 0, MAX_GRAMS, false);
                meal.remainingWeight = meal.cookedWeight;
                saveAndNotify();
                cout << "Cooked weight saved!\n";
            } else if (action == 2) {
                editMeal(meal);
            } else if (action == 3) {
                const string name = meal.name;
                cout << "Delete meal '" << name << "'?\n"
                     << "Previously recorded eatings will remain unchanged.\n"
                     << "1. Yes, Delete\n2. Cancel\n";
                if (askInt("Choose: ", 1, 2) == 1) {
                    meals.erase(meals.begin() + (choice - 1));
                    saveAndNotify();
                    cout << "Meal deleted.\n";
                }
            }
        } else {
            cout << "1. Change Cooked Weight\n"
                 << "2. Edit Meal\n"
                 << "3. Delete Meal\n"
                 << "4. Go Back\n";
            int action = askInt("Choose: ", 1, 4);
            if (action == 1) {
                meal.cookedWeight = askDouble("New cooked meal weight (g): ", 0, MAX_GRAMS, false);
                meal.remainingWeight = meal.cookedWeight;
                saveAndNotify();
                cout << "Cooked weight updated!\n";
            } else if (action == 2) {
                editMeal(meal);
            }
            if (action == 3) {
                const string name = meal.name;
                cout << "Delete meal '" << name << "'?\n"
                     << "Previously recorded eatings will remain unchanged.\n"
                     << "1. Yes, Delete\n2. Cancel\n";
                if (askInt("Choose: ", 1, 2) == 1) {
                    meals.erase(meals.begin() + (choice - 1));
                    saveAndNotify();
                    cout << "Meal deleted.\n";
                }
            }
        }
    }
}

void mealsMenu() {
    while (true) {
        cout << "\n========== MEALS MENU ==========\n"
             << "1. Create New Meal\n"
             << "2. Saved Meals\n"
             << "3. Go Back\n";
        switch (askInt("Choose: ", 1, 3)) {
            case 1: createNewMeal(); break;
            case 2: savedMeals(); break;
            case 3: return;
        }
    }
}

// ---------- Eatings and dates ----------
void setTodaysGoal(const string& date) {
    Day* day = findDay(date);
    cout << "\n========== SET TODAY'S GOAL: " << date << " ==========\n";
    if (day && day->hasGoal) {
        cout << "Current goal:\n";
        showMacros(day->goal, "DAILY GOAL");
        cout << "1. Change Goal\n2. Clear Goal\n3. Go Back\n";
        int action = askInt("Choose: ", 1, 3);
        if (action == 3) return;
        if (action == 2) {
            day->hasGoal = false;
            day->goal = {};
            saveAndNotify();
            cout << "Today's goal cleared.\n";
            return;
        }
    }

    cout << "Enter your daily goals. Use 0 for a macro without a target.\n";
    Macros goal;
    goal.protein = askDouble("Protein goal (g): ", 0, MAX_GRAMS);
    goal.fat = askDouble("Fat goal (g): ", 0, MAX_GRAMS);
    goal.carbs = askDouble("Carbs goal (g): ", 0, MAX_GRAMS);
    goal.calories = askDouble("Calorie goal (kcal): ", 0, MAX_GRAMS);
    if (!day) {
        days.push_back({date, {}, false, {}});
        day = &days.back();
    }
    day->goal = goal;
    day->hasGoal = true;
    saveAndNotify();
    cout << "Today's goal saved!\n";
}

void printDay(const Day& day) {
    cout << "\n========== EATINGS: " << day.date << " ==========\n";
    if (day.eatings.empty()) cout << "No eatings recorded.\n";
    Macros total;
    for (size_t i = 0; i < day.eatings.size(); ++i) {
        const Eating& eating = day.eatings[i];
        cout << "\nEating " << (i + 1) << ":\n";
        vector<string> names = {"TOTAL EATING"};
        double totalPortion = 0;
        for (const EatingItem& item : eating.items) {
            names.push_back(item.mealName);
            totalPortion += item.portion;
        }
        int width = tableNameWidth("Meal", names);
        tableHeader("Meal", width, true);
        for (const EatingItem& item : eating.items)
            tableRow(item.mealName, item.totals, width, true, item.portion);
        tableSeparator(width, true);
        tableRow("TOTAL EATING", eating.totals, width, true, totalPortion);
        tableSeparator(width, true);
        addMacros(total, eating.totals);
    }
    cout << "\n---------- DAILY TOTAL AND GOAL ----------\n";
    const int width = tableNameWidth("Summary", {"TOTAL FOR DAY SO FAR", "GOAL FOR THIS DAY"});
    tableHeader("Summary", width);
    tableRow("TOTAL FOR DAY SO FAR", total, width);
    if (day.hasGoal)
        tableRow("GOAL FOR THIS DAY", day.goal, width);
    else {
        cout << left << setw(width) << "GOAL FOR THIS DAY" << right
             << setw(PROTEIN_WIDTH) << "--"
             << setw(FAT_WIDTH) << "--"
             << setw(CARBS_WIDTH) << "--"
             << setw(CALORIES_WIDTH) << "--" << '\n';
    }
    tableSeparator(width);
    if (!day.hasGoal) cout << "Daily goal not set.\n";
}

void addEating(const string& date) {
    if (meals.empty()) {
        cout << "You need to create a meal first.\n";
        return;
    }

    Eating newEating;

    while (true) {
        cout << "\n========== CREATE EATING ==========\n";
        if (!newEating.items.empty()) {
            cout << "Meals added to this eating:\n";
            vector<string> names = {"TOTAL EATING"};
            double weight = 0;
            for (const EatingItem& item : newEating.items) {
                names.push_back(item.mealName);
                weight += item.portion;
            }
            const int width = tableNameWidth("Meal", names);
            tableHeader("Meal", width, true);
            for (const EatingItem& item : newEating.items)
                tableRow(item.mealName, item.totals, width, true, item.portion);
            tableSeparator(width, true);
            tableRow("TOTAL EATING", newEating.totals, width, true, weight);
            tableSeparator(width, true);
        }
        cout << "\nAvailable meals:\n";
        for (size_t i = 0; i < meals.size(); ++i) {
            cout << (i + 1) << ". " << meals[i].name;
            if (meals[i].cookedWeight == 0)
                cout << " [No cooked weight]";
            cout << '\n';
        }
        cout << "0. " << (newEating.items.empty() ? "Cancel Eating" : "Finish and Save Eating") << '\n';
        int choice = askInt("Choose meal to add: ", 0, static_cast<int>(meals.size()));
        if (choice == 0) {
            if (newEating.items.empty()) {
                cout << "Eating canceled.\n";
                return;
            }
            cout << "\n========== EATING SUMMARY ==========\n";
            vector<string> names = {"TOTAL EATING"};
            double weight = 0;
            for (const EatingItem& item : newEating.items) {
                names.push_back(item.mealName);
                weight += item.portion;
            }
            const int width = tableNameWidth("Meal", names);
            tableHeader("Meal", width, true);
            for (const EatingItem& item : newEating.items)
                tableRow(item.mealName, item.totals, width, true, item.portion);
            tableSeparator(width, true);
            tableRow("TOTAL EATING", newEating.totals, width, true, weight);
            tableSeparator(width, true);
            cout << "1. Save Eating\n2. Continue Adding Meals\n3. Cancel Eating\n";
            int action = askInt("Choose: ", 1, 3);
            if (action == 2) continue;
            if (action == 3) {
                cout << "Eating canceled.\n";
                return;
            }
            Day* day = findDay(date);
            if (!day) {
                days.push_back({date, {}, false, {}});
                day = &days.back();
            }
            day->eatings.push_back(move(newEating));
            saveAndNotify();
            cout << "Eating saved with " << day->eatings.back().items.size()
                 << " meal portion(s)!\n";
            return;
        }

        const size_t index = static_cast<size_t>(choice - 1);
        const Meal& meal = meals[index];
        if (meal.cookedWeight == 0) {
            cout << "Enter its cooked weight first in Meals Menu > Saved Meals.\n";
            continue;
        }

        int macroChoice;
        double wholeMealMacro;
        while (true) {
            cout << "\nCalculate portion of " << meal.name << " by:\n"
                 << "1. Protein\n2. Fat\n3. Carbs\n4. Calories\n5. Back to Meal List\n";
            macroChoice = askInt("Choose: ", 1, 5);
            if (macroChoice == 5) break;
            wholeMealMacro = macroByChoice(meal.totals, macroChoice);
            if (wholeMealMacro > 0) break;
            cout << "This meal contains no " << macroLabel(macroChoice)
                 << ". Please choose another macro.\n";
        }
        if (macroChoice == 5) continue;

        // Sanity limit on input only (portion weight <= MAX_GRAMS).
        const double maximumTarget = wholeMealMacro * MAX_GRAMS / meal.cookedWeight;
        double target = askDouble("Enter desired " + macroLabel(macroChoice) + ": ",
                                  0, maximumTarget, false);

        const double portion = (target / wholeMealMacro) * meal.cookedWeight;
        const Macros portionMacros = scaled(meal.totals, portion / meal.cookedWeight);
        cout << "\n========== PORTION RESULT ==========\n"
             << "Meal: " << meal.name << '\n'
             << "Eat " << portion << " g of the cooked meal.\n";
        showMacros(portionMacros, "PORTION");
        cout << "1. Add to This Eating\n2. Cancel This Portion\n";
        if (askInt("Choose: ", 1, 2) != 1) continue;

        newEating.items.push_back({meal.name, portion, portionMacros});
        addMacros(newEating.totals, portionMacros);
        cout << "Meal added. Select another meal or choose 0 to finish eating.\n";
    }
}

// Deleting eating changes totals for its date immediately.
void deleteEatingFromDate(const string& date) {
    Day* day = findDay(date);
    if (!day || day->eatings.empty()) {
        cout << "There are no eatings to delete for " << date << ".\n";
        return;
    }
    cout << "\n========== DELETE EATING: " << date << " ==========\n";
    for (size_t i = 0; i < day->eatings.size(); ++i) {
        cout << i + 1 << ". ";
        const Eating& eating = day->eatings[i];
        for (size_t j = 0; j < eating.items.size(); ++j) {
            if (j) cout << " + ";
            cout << eating.items[j].mealName;
        }
        cout << '\n';
        showMacros(eating.totals, "EATING TOTAL");
    }
    cout << "0. Cancel\n";
    int choice = askInt("Select eating to delete: ", 0, static_cast<int>(day->eatings.size()));
    if (choice == 0) return;
    cout << "Delete eating " << choice << "? This removes its macros from the daily total.\n"
         << "1. Yes, Delete\n2. Cancel\n";
    if (askInt("Choose: ", 1, 2) != 1) return;
    day->eatings.erase(day->eatings.begin() + (choice - 1));
    // Do not show empty dates in history unless they have a saved daily goal.
    if (day->eatings.empty() && !day->hasGoal) {
        days.erase(remove_if(days.begin(), days.end(), [&](const Day& d) {
            return d.date == date;
        }), days.end());
    }
    saveAndNotify();
    cout << "Eating deleted. The daily total has been updated.\n";
}

void eatingsMenu(const string& date) {
    while (true) {
        cout << "\n========== EATINGS: " << date << " ==========\n"
             << "1. Add Eating\n"
             << "2. View Today's Eatings\n"
             << "3. Delete Eating\n"
             << "4. Go Back\n";
        int choice = askInt("Choose: ", 1, 4);
        if (choice == 1) addEating(date);
        else if (choice == 2) {
            const Day* day = findDay(date);
            if (day) printDay(*day);
            else {
                Day emptyDay;
                emptyDay.date = date;
                printDay(emptyDay);
            }
        } else if (choice == 3) deleteEatingFromDate(date);
        else return;
    }
}

void viewDates() {
    while (true) {
        if (days.empty()) {
            cout << "\nNo dates with recorded eatings or goals yet.\n";
            return;
        }
        // Rebuild indexes after a deletion, because erase vector shifts elements.
        vector<size_t> sorted(days.size());
        iota(sorted.begin(), sorted.end(), 0);
        sort(sorted.begin(), sorted.end(), [](size_t a, size_t b) {
            return days[a].date > days[b].date;
        });
        cout << "\n========== VIEW DATES ==========\n";
        for (size_t i = 0; i < sorted.size(); ++i) {
            const Day& day = days[sorted[i]];
            cout << (i + 1) << ". " << day.date << " ("
                 << day.eatings.size() << " eatings)\n";
        }
        cout << "0. Go Back\n";
        int choice = askInt("Choose date: ", 0, static_cast<int>(sorted.size()));
        if (choice == 0) return;
        const string date = days[sorted[choice - 1]].date;
        while (true) {
            Day* day = findDay(date);
            if (!day) break;
            printDay(*day);
            cout << "1. Delete Eating from This Date\n2. Go Back\n";
            if (askInt("Choose: ", 1, 2) == 2) break;
            deleteEatingFromDate(date);
        }
    }
}

void todayMenu() {
    while (true) {
        const string date = todayDate();
        cout << "\n========== TODAY: " << date << " ==========\n"
             << "1. Products Menu\n"
             << "2. Meals Menu\n"
             << "3. Eatings\n"
             << "4. Set Today's Goal\n"
             << "5. Go Back\n";
        switch (askInt("Choose: ", 1, 5)) {
            case 1: productsMenu(); break;
            case 2: mealsMenu(); break;
            case 3: eatingsMenu(date); break;
            case 4: setTodaysGoal(date); break;
            case 5: return;
        }
    }
}

int main() {
    cout << fixed << setprecision(2);
    if (!loadData()) {
        cerr << "Could not read " << DATA_FILE
             << ". File may be damaged or incompatible.\n"
             << "The program is stopping to protect your saved data.\n";
        return 1;
    }
    while (true) {
        cout << "\n========== MACRO CALCULATOR ==========\n"
             << "1. View Dates\n"
             << "2. Today's Date (" << todayDate() << ")\n"
             << "3. Exit\n";
        switch (askInt("Choose: ", 1, 3)) {
            case 1: viewDates(); break;
            case 2: todayMenu(); break;
            case 3:
                saveAndNotify();
                cout << "Goodbye!\n";
                return 0;
        }
    }
}
