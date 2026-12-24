#pragma once

#include <QMainWindow>
#include <QUndoStack>
#include "viewport.h"

class QLabel;
class QAbstractButton;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    bool openFile(const QString &path);
    bool saveFile(const QString &path);

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    QWidget *createHeader();
    QWidget *createPanel();
    void createViewControls();
    void replaceModel(const Model &model, const QString &path);
    void updateTitle();
    void updateCounts();
    void addLine(Vec3 a, Vec3 b);
    void addCircle(Vec3 a, Vec3 b, Vec3 c);
    void colorSelection(const QColor &color);
    bool canAddObject();
    void deleteSelected();
    bool canDiscard();
    bool save(bool saveAs = false);

    QString m_path;
    QUndoStack m_undo;
    Viewport *m_scene;
    QLabel *m_nodeCount;
    QLabel *m_lineCount;
    QLabel *m_circleCount;
};
