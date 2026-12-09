#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QSqlDatabase>
#include <QSqlTableModel>

class QTabWidget;
class QLineEdit;
class QListWidget;
class QTextEdit;

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    bool openDatabase();
    bool createTables();
    void addItem(const QString &food, const QString &ingredient, const QString &amount);
    void seedDataIfEmpty();
    void setupModelAndView();
    void setIngredientFilterForFood(int foodId);
    void addFood();
    void deleteFood();
    void addIngredient();
    void deleteIngredient();

    // Find foods tab (main function)
    void setupFindTab();
    void reloadFindIngredients();
    void updateMatchingFoods();
    void showSelectedFoodRecipe();

private:
    QTabWidget *tabs = nullptr;
    QWidget *findTab = nullptr;
    QLineEdit *findFilter = nullptr;
    QListWidget *findIngredientList = nullptr;
    QListWidget *findFoodList = nullptr;
    QTextEdit *findRecipeView = nullptr;
    bool updatingFindIngredients = false;

    Ui::MainWindow *ui;
    QSqlDatabase db;
    QSqlTableModel *foodModel = nullptr;
    QSqlTableModel *ingredientModel = nullptr;
    bool updatingRecipeText = false;
};

#endif // MAINWINDOW_H
