#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <QtWidgets>
#include <QtConcurrent/QtConcurrentRun>
#include <QFutureWatcher>
#include <QDesktopServices>
#include <QProcess>
#include <QCollator>
#include <QPixmapCache>
#include <QThreadPool>
#include <algorithm>
#include <array>
#include <atomic>
#include <memory>
#include <utility>
#include "core.h"
#include "background_read.h"
#include "pad_input.h"
#include "xinput_backend.h"

namespace {
const int PathRole=Qt::UserRole+1, DirRole=Qt::UserRole+2;
constexpr int ReadPollMs = 25;
constexpr int SlowReadPollMs = 100;
constexpr int ReadTimeoutMs = 10000;
QString from16(const char16_t *s) {return QString::fromUtf16(s);}
const char16_t *u16(const QString &s) {return reinterpret_cast<const char16_t*>(s.utf16());}
QString native(const QString &s){return QDir::toNativeSeparators(s);}
QString cleanLocation(QString p){
    p=QDir::fromNativeSeparators(p);
    if(p.size()==2&&p.at(1)==':')p+='/';
    p=QDir::cleanPath(p);
    if(p.size()==2&&p.at(1)==':')p+='/';
    return p;
}
bool driveRoot(const QString &p){return p.size()==3&&p.at(1)==':'&&p.at(2)=='/';}
QString addressLocation(QString p,const QString &base){
    p=QDir::fromNativeSeparators(p.trimmed());
    if(p.isEmpty())return base;
    if(p.size()>=2&&p.at(1)==':'){
        if(p.size()>2&&p.at(2)!='/')p.insert(2,'/');
        return cleanLocation(p);
    }
    if(p.startsWith('/')&&!p.startsWith("//")&&base.size()>=2&&base.at(1)==':')return cleanLocation(base.left(2)+p);
    return cleanLocation(QDir::isAbsolutePath(p)?p:QDir(base).filePath(p));
}
QString label(const QString &p){auto n=QFileInfo(p).fileName();return n.isEmpty()?native(p):n;}
QString sizeText(quint64 n){double v=n;QStringList units={"B","KB","MB","GB","TB"};int i=0;while(v>=1024&&i<4){v/=1024;++i;}return QString::number(v,'f',i?1:0)+" "+units[i];}
QIcon glyph(const QString &name,bool dark=true){
    QIcon icon;
    for(int sz:{22,54,96}){
        QPixmap pm(sz,sz);pm.fill(Qt::transparent);QPainter p(&pm);p.setRenderHint(QPainter::Antialiasing);p.scale(sz/32.0,sz/32.0);
        QColor ink=dark?QColor("#d6e1f1"):QColor("#43516a");
        QPen pen(ink,2,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin);p.setPen(pen);p.setBrush(Qt::NoBrush);
        if(name=="folder"||name=="home"||name=="downloads"||name=="pictures"||name=="music"||name=="videos"||name=="desktop"||name=="documents"){
            p.setPen(Qt::NoPen);p.setBrush(QColor("#2681ca"));QPainterPath a;a.moveTo(2,8);a.quadTo(2,5,5,5);a.lineTo(12,5);a.lineTo(16,9);a.lineTo(27,9);a.quadTo(30,9,30,12);a.lineTo(30,26);a.lineTo(2,26);a.closeSubpath();p.drawPath(a);
            QLinearGradient g(0,11,0,29);g.setColorAt(0,QColor("#79c6ff"));g.setColorAt(1,QColor("#3899eb"));p.setBrush(g);p.drawRoundedRect(QRectF(2,11,28,17),2.5,2.5);
            if(name!="folder"){p.setPen(QPen(QColor("#165283"),1.8,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));if(name=="downloads"){p.drawLine(16,14,16,22);p.drawLine(12,18,16,22);p.drawLine(20,18,16,22);p.drawLine(11,25,21,25);}else if(name=="home"){p.drawPolyline(QPolygonF(QList<QPointF>{{10,19},{16,14},{22,19}}));p.drawRect(QRectF(12,19,8,6));}else if(name=="pictures"){p.drawRect(QRectF(10,15,12,10));p.drawPolyline(QPolygonF(QList<QPointF>{{11,23},{15,19},{18,22},{21,18}}));}else if(name=="music"){p.drawLine(18,15,18,23);p.drawLine(18,15,23,17);p.drawEllipse(QRectF(13,21,5,4));}else if(name=="videos"){p.drawRect(QRectF(10,15,12,10));p.drawLine(14,15,14,25);p.drawLine(18,15,18,25);}else {p.drawRoundedRect(QRectF(11,15,10,10),1,1);}}
        }else if(name=="file"||name=="exe"||name=="archive"||name=="image"||name=="audio"){
            QPainterPath f;f.moveTo(7,3);f.lineTo(20,3);f.lineTo(26,9);f.lineTo(26,29);f.lineTo(7,29);f.closeSubpath();p.setPen(QPen(QColor("#91a6bc"),1));p.setBrush(QColor("#dce7f4"));p.drawPath(f);p.setPen(QPen(QColor("#91a6bc"),1));p.drawPolyline(QPolygonF(QList<QPointF>{{20,3},{20,9},{26,9}}));
            QColor c=name=="exe"?QColor("#5f80d8"):name=="archive"?QColor("#d39742"):name=="image"?QColor("#38a88a"):name=="audio"?QColor("#a184d5"):QColor("#8296b2");p.setBrush(c);p.setPen(Qt::NoPen);p.drawRoundedRect(QRectF(9,15,15,9),2,2);p.setPen(Qt::white);QFont font=p.font();font.setPixelSize(6);font.setBold(true);p.setFont(font);p.drawText(QRectF(9,15,15,9),Qt::AlignCenter,name=="exe"?"EXE":name=="archive"?"ZIP":name=="image"?"IMG":name=="audio"?"AUD":"FILE");
        }else if(name=="drive"){p.setBrush(QColor("#8496ac"));p.setPen(Qt::NoPen);p.drawRoundedRect(QRectF(3,9,26,16),4,4);p.setBrush(QColor("#536478"));p.drawRoundedRect(QRectF(3,20,26,5),2,2);p.setBrush(QColor("#6be1ac"));p.drawEllipse(QRectF(23,21,2,2));}
        else if(name=="back"||name=="forward"||name=="up"){p.translate(16,16);if(name=="forward")p.rotate(180);if(name=="up")p.rotate(90);p.drawLine(-8,0,8,0);p.drawPolyline(QPolygonF(QList<QPointF>{{-1,-7},{-8,0},{-1,7}}));}
        else if(name=="refresh"){p.drawArc(QRectF(7,7,18,18),30*16,290*16);p.drawPolyline(QPolygonF(QList<QPointF>{{19,6},{25,7},{25,13}}));}
        else if(name=="grid"){for(int y:{7,18})for(int x:{7,18})p.drawRoundedRect(QRectF(x,y,7,7),1,1);}
        else if(name=="list"){for(int y:{8,16,24}){p.drawPoint(6,y);p.drawLine(11,y,26,y);}}
        else if(name=="plus"){p.drawLine(7,16,25,16);p.drawLine(16,7,16,25);}
        else if(name=="search"){p.drawEllipse(QRectF(6,6,14,14));p.drawLine(18,18,26,26);}
        else if(name=="more"){for(int x:{7,16,25}){p.setBrush(ink);p.drawEllipse(QRectF(x-1,15,2,2));}}
        else if(name=="theme"){p.drawEllipse(QRectF(7,7,18,18));p.setBrush(ink);p.drawPie(QRectF(7,7,18,18),90*16,180*16);}
        else if(name=="new"){p.drawRoundedRect(QRectF(4,10,24,16),2,2);p.drawPolyline(QPolygonF(QList<QPointF>{{4,10},{4,6},{13,6},{17,10}}));p.drawLine(12,18,20,18);p.drawLine(16,14,16,22);}
        else if(name=="close"){p.drawLine(9,9,23,23);p.drawLine(23,9,9,23);}
        p.end();icon.addPixmap(pm);
    }return icon;
}
// One record per entry; the directory prefix is stored only once.
struct Entry{QString name;quint64 size;qint64 modified;uint32_t flags;};
struct Scan{QVector<Entry> entries;QString error;};
using Generation=std::shared_ptr<std::atomic<quint64>>;
struct ScanContext{Scan result;Generation latest;quint64 id;};
int32_t scanCurrent(void *ctx){auto *c=static_cast<ScanContext*>(ctx);return c->latest->load(std::memory_order_relaxed)==c->id;}
void appendEntry(void *ctx,const char16_t *n,uint32_t f,uint64_t z,int64_t t){static_cast<ScanContext*>(ctx)->result.entries.append({from16(n),z,t,f});}
Scan scan(QString p,bool hidden,Generation latest,quint64 id){
    ScanContext c{{},std::move(latest),id};char16_t err[1024]={};
    if(rf_list(u16(native(p)),hidden,appendEntry,scanCurrent,&c,err,1024))c.result.error=from16(err);
    if(!scanCurrent(&c))return {}; // release abandoned data before returning
    return std::move(c.result);
}
QString suffix(const QString &name){auto dot=name.lastIndexOf('.');return dot<0?QString():name.mid(dot+1);}
QString kind(const QString &name,bool dir){if(dir)return "folder";auto e=suffix(name).toLower();if(e=="exe"||e=="msi"||e=="bat"||e=="cmd")return "exe";if(e=="zip"||e=="rar"||e=="7z"||e=="tar"||e=="gz")return "archive";if(e=="jpg"||e=="jpeg"||e=="png"||e=="webp"||e=="bmp"||e=="gif")return "image";if(e=="mp3"||e=="wav"||e=="flac"||e=="ogg")return "audio";return "file";}
class FileModel final:public QAbstractTableModel{
    QVector<Entry> entries;QString prefix;bool dark=true;mutable QHash<QString,QIcon> icons;
public:
    using QAbstractTableModel::QAbstractTableModel;
    int rowCount(const QModelIndex &p={})const override{return p.isValid()?0:int(entries.size());}
    int columnCount(const QModelIndex &p={})const override{return p.isValid()?0:4;}
    QVariant headerData(int section,Qt::Orientation o,int role)const override{
        if(o==Qt::Horizontal&&role==Qt::DisplayRole){switch(section){case 0:return QStringLiteral("Nome");case 1:return QStringLiteral("Tipo");case 2:return QStringLiteral("Tamanho");case 3:return QStringLiteral("Modificado");}}
        return QAbstractTableModel::headerData(section,o,role);
    }
    void replace(QString directory,QVector<Entry> next={}){
        beginResetModel();prefix=std::move(directory);if(!prefix.endsWith('/'))prefix+='/';entries=std::move(next);endResetModel();
    }
    const Entry &entry(int row)const{return entries.at(row);}
    QString type(const Entry &e)const{QString t=(e.flags&1)?QStringLiteral("Pasta"):suffix(e.name).toUpper();if(t.isEmpty())t=QStringLiteral("Arquivo");if(e.flags&2)t+=QStringLiteral(" (link)");return t;}
    void setDark(bool d){dark=d;icons.clear();if(!entries.isEmpty())emit dataChanged(index(0,0),index(rowCount()-1,0),{Qt::DecorationRole});}
    QVariant data(const QModelIndex &i,int role)const override{
        if(!i.isValid()||i.row()<0||i.row()>=entries.size()||i.column()<0||i.column()>=4)return {};
        const auto &e=entry(i.row());const bool dir=e.flags&1;
        switch(role){
        case PathRole:return prefix+e.name;
        case DirRole:return dir;
        case Qt::ToolTipRole: return native(prefix+e.name);
        case Qt::DecorationRole:if(i.column()==0){auto k=kind(e.name,dir);auto it=icons.constFind(k);if(it!=icons.cend())return QVariant::fromValue(*it);auto icon=glyph(k,dark);icons.insert(k,icon);return QVariant::fromValue(icon);}return {};
        case Qt::DisplayRole:switch(i.column()){case 0:return e.name;case 1:return type(e);case 2:return dir?QString():sizeText(e.size);case 3:return e.modified?QDateTime::fromSecsSinceEpoch(e.modified).toLocalTime().toString("dd/MM/yyyy HH:mm"):QString();}break;
        }return {};
    }
};
struct Job{uint32_t op;QString source,dest;};
struct JobResult{QString error;QStringList done;};
JobResult runJobs(QVector<Job> jobs){JobResult r;for(const auto &j:jobs){char16_t err[1024]={};QString a=native(j.source),b=native(j.dest);if(rf_operation(j.op,u16(a),b.isEmpty()?nullptr:u16(b),err,1024)){r.error=label(j.source)+": "+from16(err);break;}r.done<<j.source;}return r;}
struct Tab{QStringList paths;int index=0;QString path()const{return paths.at(index);}};
class SortFilter:public QSortFilterProxyModel{
    QCollator collator;
public:
    explicit SortFilter(QObject *p=nullptr):QSortFilterProxyModel(p){collator.setCaseSensitivity(Qt::CaseInsensitive);}
protected:bool lessThan(const QModelIndex &a,const QModelIndex &b)const override{
    auto *m=static_cast<const FileModel*>(sourceModel());const auto &x=m->entry(a.row()),&y=m->entry(b.row());
    const bool ad=x.flags&1,bd=y.flags&1;
    if(ad!=bd)return sortOrder()==Qt::AscendingOrder?ad:!ad;
    if(a.column()==2&&x.size!=y.size)return x.size<y.size;
    if(a.column()==3&&x.modified!=y.modified)return x.modified<y.modified;
    if(a.column()==1){int c=collator.compare(m->type(x),m->type(y));if(c)return c<0;}
    return collator.compare(x.name,y.name)<0;
}
};
}
class Window:public QMainWindow{
    FileModel *model;SortFilter *proxy;QListView *grid=nullptr;QTreeView *details=nullptr;QStackedWidget *stack;QItemSelectionModel *selection;
    int sortColumn=0;Qt::SortOrder sortOrder=Qt::AscendingOrder;
    QThreadPool jobPool;
    std::array<BackgroundRead<Scan>, 2> scans;
    BackgroundRead<QString> diskRead;
    QTimer readTimer;
    QElapsedTimer scanClock, diskClock;
    Generation latest=std::make_shared<std::atomic<quint64>>(0);
    bool scanPending = false, testing = false;
    int activeScan = -1;
    quint64 diskRequest = 0, activeDisk = 0;
    QListWidget *places;QTabBar *tabs;QLineEdit *address,*search;QLabel *status=nullptr,*space,*heading;QToolButton *back,*forward,*up,*refresh,*gridButton,*listButton,*themeButton,*newButton,*moreButton,*plusButton;
    QVector<Tab> histories;QStringList clipboard;bool cut=false,hidden=false,dark=true,busy=false;quint64 generation=0;int active=0;
    XInputBackend controller;pad::Input padInput;QTimer *padTimer=nullptr;QElapsedTimer padClock;QAction *padAction=nullptr;
    QString scanError; QHash<QString,QIcon> icons;QAction *hiddenAction,*themeAction;QMenu *options;QSettings settings;
public:
    explicit Window(bool test=false):testing(test),settings(QSettings::IniFormat,QSettings::UserScope,"Rusfile","Rusfile Manager"){
        jobPool.setMaxThreadCount(1);
        jobPool.setExpiryTimeout(1000);
        readTimer.setInterval(ReadPollMs);
        connect(&readTimer, &QTimer::timeout, this, [this]{ pollReads(); });
        setWindowTitle("Rusfile Manager");resize(1040,660);setMinimumSize(600,390);
        dark=settings.value("dark",true).toBool();hidden=settings.value("hidden",false).toBool();
        auto *root=new QWidget;setCentralWidget(root);auto *outer=new QVBoxLayout(root);outer->setContentsMargins(0,0,0,0);outer->setSpacing(0);
        auto *bar=new QWidget;bar->setObjectName("toolbar");auto *tools=new QHBoxLayout(bar);tools->setContentsMargins(12,9,12,9);tools->setSpacing(5);
        back=button(tools,"back","Voltar",[this]{step(-1);});forward=button(tools,"forward","Avançar",[this]{step(1);});up=button(tools,"up","Pasta acima",[this]{goUp();});refresh=button(tools,"refresh","Atualizar",[this]{reload();});
        address=new QLineEdit;address->setPlaceholderText("Caminho da pasta");address->setClearButtonEnabled(true);address->setMinimumWidth(120);tools->addWidget(address,1);connect(address,&QLineEdit::returnPressed,this,[this]{navigate(addressLocation(address->text(),current()));});
        search=new QLineEdit;search->setPlaceholderText("Pesquisar nesta pasta");search->setClearButtonEnabled(true);search->setMaximumWidth(205);search->setMinimumWidth(100);tools->addWidget(search);connect(search,&QLineEdit::textChanged,this,[this](const QString &s){proxy->setFilterFixedString(s);updateStatus();});
        gridButton=button(tools,"grid","Ícones",[this]{view(true);});listButton=button(tools,"list","Detalhes",[this]{view(false);});gridButton->setCheckable(true);listButton->setCheckable(true);
        newButton=button(tools,"new","Nova pasta",[this]{newFolder();});themeButton=button(tools,"theme","Alternar tema",[this]{toggleTheme();});moreButton=button(tools,"more","Mais opções",[]{});outer->addWidget(bar);
        auto *split=new QSplitter;split->setChildrenCollapsible(false);split->setHandleWidth(3);outer->addWidget(split,1);
        auto *side=new QWidget;side->setObjectName("sidebar");auto *sl=new QVBoxLayout(side);sl->setContentsMargins(10,10,10,8);sl->setSpacing(8);places=new QListWidget;places->setFrameShape(QFrame::NoFrame);places->setIconSize(QSize(21,21));places->setSpacing(1);sl->addWidget(places,1);side->setMinimumWidth(142);split->addWidget(side);
        auto *right=new QWidget;auto *rl=new QVBoxLayout(right);rl->setContentsMargins(0,0,0,0);rl->setSpacing(0);split->addWidget(right);split->setStretchFactor(1,1);split->setSizes({204,836});
        auto *tabrow=new QWidget;tabrow->setObjectName("tabrow");auto *tl=new QHBoxLayout(tabrow);tl->setContentsMargins(10,5,10,0);tl->setSpacing(5);tabs=new QTabBar;tabs->setTabsClosable(false);tabs->setExpanding(false);tabs->setElideMode(Qt::ElideRight);tabs->setUsesScrollButtons(true);tl->addWidget(tabs,1);plusButton=button(tl,"plus","Nova aba",[this]{addTab(current());});rl->addWidget(tabrow);
        auto *head=new QWidget;auto *hl=new QHBoxLayout(head);hl->setContentsMargins(18,10,12,8);heading=new QLabel;heading->setObjectName("heading");hl->addWidget(heading,1);rl->addWidget(head);
        model=new FileModel(this);proxy=new SortFilter(this);proxy->setSourceModel(model);proxy->setFilterKeyColumn(0);proxy->setFilterCaseSensitivity(Qt::CaseInsensitive);proxy->setDynamicSortFilter(true);proxy->sort(0);
        selection=new QItemSelectionModel(proxy,this);stack=new QStackedWidget;rl->addWidget(stack,1);
        auto *foot=new QWidget;foot->setObjectName("footer");auto *fl=new QHBoxLayout(foot);fl->setContentsMargins(16,7,16,7);status=new QLabel;space=new QLabel;fl->addWidget(status,1);fl->addWidget(space);outer->addWidget(foot);
        options=new QMenu(this);options->addAction("Nova aba",this,[this]{addTab(current());});options->addAction("Nova pasta",this,[this]{newFolder();});options->addSeparator();hiddenAction=options->addAction("Mostrar arquivos ocultos",this,[this]{hidden=hiddenAction->isChecked();settings.setValue("hidden",hidden);reload();});hiddenAction->setCheckable(true);hiddenAction->setChecked(hidden);themeAction=options->addAction("Tema escuro",this,[this]{toggleTheme();});themeAction->setCheckable(true);padAction=options->addAction("Controle XInput",this,[this]{settings.setValue("xinput",padAction->isChecked());configurePad();});padAction->setCheckable(true);padAction->setChecked(settings.value("xinput",true).toBool());options->addSeparator();options->addAction("Sobre",this,[this]{QMessageBox::about(this,"Rusfile Manager","Rusfile Manager 0.2 — Qt Widgets + Rust\nQt "+QString(qVersion())+"\nInterface raster, executável estático.");});moreButton->setMenu(options);moreButton->setPopupMode(QToolButton::InstantPopup);
        connect(tabs,&QTabBar::currentChanged,this,[this](int i){if(i>=0&&i<histories.size()){active=i;reload();}});connect(places,&QListWidget::itemClicked,this,[this](QListWidgetItem *i){auto p=i->data(PathRole).toString();if(!p.isEmpty())navigate(p);});connect(selection,&QItemSelectionModel::selectionChanged,this,[this]{updateStatus();});
        shortcut("Alt+Left",[this]{step(-1);});shortcut("Alt+Right",[this]{step(1);});shortcut("Alt+Up",[this]{goUp();});shortcut("F5",[this]{reload();});shortcut("Ctrl+L",[this]{address->setFocus();address->selectAll();});shortcut("Ctrl+F",[this]{search->setFocus();search->selectAll();});shortcut("Ctrl+T",[this]{addTab(current());});shortcut("Ctrl+W",[this]{closeTab(active);});shortcut("Ctrl+H",[this]{hidden=!hidden;hiddenAction->setChecked(hidden);settings.setValue("hidden",hidden);reload();});shortcut("Ctrl+Shift+N",[this]{newFolder();});
        // Text fields keep native copy/paste and enter handling; the file shortcuts are scoped below.
        applyTheme();view(settings.value("grid",true).toBool());if(!testing){addTab(QDir::homePath());padTimer=new QTimer(this);padTimer->setTimerType(Qt::CoarseTimer);connect(padTimer,&QTimer::timeout,this,[this]{pollPad();});padClock.start();connect(qApp,&QGuiApplication::applicationStateChanged,this,[this](Qt::ApplicationState){padInput.reset();});configurePad();}
    }
    ~Window() override {latest->fetch_add(1,std::memory_order_relaxed);}
    int testModelAndViews(){
        if(!pad::selfTest())return 21;
        tabs->addTab("Teste");installTabClose(0);updateTabClose();
        if(!tabs->tabButton(0,QTabBar::RightSide)||tabs->tabButton(0,QTabBar::RightSide)->isEnabled())return 22;
        tabs->addTab("Teste 2");installTabClose(1);updateTabClose();
        if(!tabs->tabButton(0,QTabBar::RightSide)->isEnabled()||!tabs->tabButton(1,QTabBar::RightSide)->isEnabled())return 23;
        tabs->removeTab(1);tabs->removeTab(0);
        for(int i=0;i<places->count();++i)if(places->item(i)->text().contains("FAVORITOS"))return 24;
        QVector<Entry> sample={{QStringLiteral("pasta"),0,0,1},{QStringLiteral("ação.exe"),8,10,0},{QStringLiteral("grande.txt"),4096,20,2}};
        for(int i=0;i<10000;++i)sample.append({QStringLiteral("item_%1.bin").arg(i),100,30,0});
        model->replace("Z:/",std::move(sample));
        if(model->rowCount()!=10003||model->columnCount()!=4)return 10;
        if(model->index(1,0).data(PathRole).toString()!=QStringLiteral("Z:/ação.exe"))return 11;
        if(model->index(2,1).data().toString()!=QStringLiteral("TXT (link)"))return 12;
        proxy->sort(2,Qt::AscendingOrder);
        if(!proxy->index(0,0).data(DirRole).toBool()||proxy->index(1,0).data().toString()!=QStringLiteral("ação.exe"))return 13;
        proxy->sort(2,Qt::DescendingOrder);sortColumn=2;sortOrder=Qt::DescendingOrder;
        if(!proxy->index(0,0).data(DirRole).toBool()||proxy->index(1,0).data().toString()!=QStringLiteral("grande.txt"))return 14;
        proxy->setFilterFixedString(QStringLiteral("AÇÃO"));if(proxy->rowCount()!=1)return 15;
        view(true);selection->select(proxy->index(0,0),QItemSelectionModel::Select|QItemSelectionModel::Rows);
        if(selected()!=QStringList{QStringLiteral("Z:/ação.exe")})return 16;
        view(false);if(grid||!details||stack->count()!=1||details->selectionModel()!=selection||selected().size()!=1)return 17;
        view(true);if(details||!grid||stack->count()!=1||grid->selectionModel()!=selection||selected().size()!=1)return 18;
        model->setDark(false);if(model->index(1,0).data(Qt::DecorationRole).value<QIcon>().isNull())return 19;
        model->replace("C:/");if(proxy->rowCount()!=0||!selected().isEmpty())return 20;
        QTemporaryDir temp;
        if (!temp.isValid() || !QDir(temp.path()).mkdir("destino")) return 25;
        const auto target = temp.filePath("destino");
        QFile file(QDir(target).filePath("ação.txt"));
        if (!file.open(QIODevice::WriteOnly)) return 26;
        file.close();
        addTab(temp.path());
        navigate(target);
        QEventLoop reads;
        connect(&readTimer, &QTimer::timeout, &reads, [this, &reads]{ if (!scanPending) reads.quit(); });
        QTimer::singleShot(5000, &reads, &QEventLoop::quit);
        if (scanPending) reads.exec();
        if (scanPending || !scanError.isEmpty() || model->rowCount() != 1
                || model->index(0, 0).data().toString() != QStringLiteral("ação.txt")) return 27;
        return 0;
    }
protected:void closeEvent(QCloseEvent *event)override{if(busy){QMessageBox::information(this,"Operação em andamento","Aguarde a operação de arquivos terminar antes de fechar.");event->ignore();}else{latest->fetch_add(1,std::memory_order_relaxed);readTimer.stop();settings.sync();event->accept();}}
private:
    template<class F>QToolButton *button(QHBoxLayout *l,const QString &id,const QString &tip,F f){auto *b=new QToolButton;b->setProperty("glyph",id);b->setToolTip(tip);b->setAccessibleName(tip);b->setIconSize(QSize(21,21));b->setFixedSize(35,34);connect(b,&QToolButton::clicked,this,f);l->addWidget(b);return b;}
    template<class F>void shortcut(const QString &key,F f){auto *s=new QShortcut(QKeySequence(key),this);connect(s,&QShortcut::activated,this,f);}
    template<class F>void fileShortcut(QWidget *v,const QString &key,F f){auto *s=new QShortcut(QKeySequence(key),v);s->setContext(Qt::WidgetWithChildrenShortcut);connect(s,&QShortcut::activated,this,f);}
    void installTabClose(int index){
        auto *b=new QToolButton(tabs);b->setObjectName("tabClose");b->setProperty("glyph","close");b->setIcon(ico("close"));b->setIconSize(QSize(15,15));b->setFixedSize(22,22);b->setFocusPolicy(Qt::NoFocus);b->setToolTip("Fechar aba");b->setAccessibleName("Fechar aba");
        tabs->setTabButton(index,QTabBar::RightSide,b);
        connect(b,&QToolButton::clicked,this,[this,b]{for(int i=0;i<tabs->count();++i)if(tabs->tabButton(i,QTabBar::RightSide)==b){closeTab(i);break;}});
    }
    void updateTabClose(){for(int i=0;i<tabs->count();++i)if(auto *b=tabs->tabButton(i,QTabBar::RightSide))b->setEnabled(tabs->count()>1);}
    void configurePad(){
        if(!padTimer)return;
        padInput.reset();padTimer->stop();
        if(padAction->isChecked()&&controller.load())padTimer->start(250);
    }
    void padRate(int ms){if(padTimer->interval()!=ms)padTimer->setInterval(ms);}
    QAbstractItemView *fileView()const{return qobject_cast<QAbstractItemView*>(stack->currentWidget());}
    bool ownsWidget(QWidget *w)const{for(;w;w=w->parentWidget())if(w==this)return true;return false;}
    static int arrowKey(uint16_t d){switch(d){case pad::Up:return Qt::Key_Up;case pad::Down:return Qt::Key_Down;case pad::Left:return Qt::Key_Left;case pad::Right:return Qt::Key_Right;default:return 0;}}
    static void sendKey(QWidget *w,int key){if(!w||!key)return;QKeyEvent press(QEvent::KeyPress,key,Qt::NoModifier);QCoreApplication::sendEvent(w,&press);}
    void focusFiles(){if(auto *v=fileView()){v->setFocus();if(!selection->currentIndex().isValid()&&proxy->rowCount())v->setCurrentIndex(proxy->index(0,0));}}
    void focusPlaces(){places->setFocus();if(!places->currentItem()||!(places->currentItem()->flags()&Qt::ItemIsEnabled)){for(int i=0;i<places->count();++i)if(places->item(i)->flags()&Qt::ItemIsEnabled){places->setCurrentRow(i);break;}}}
    void pollPad(){
        auto *popup=qobject_cast<QMenu*>(QApplication::activePopupWidget());
        const bool menu=popup&&ownsWidget(popup);
        if(QApplication::applicationState()!=Qt::ApplicationActive||QApplication::activeModalWidget()||(!isActiveWindow()&&!menu)||(QApplication::activePopupWidget()&&!menu)){
            padInput.reset();padRate(250);return;
        }
        XINPUT_STATE state{};bool changed=false;
        if(!controller.poll(state,changed)){padInput.reset();padRate(250);return;}
        if(changed)padInput.reset();padRate(33);
        const auto &g=state.Gamepad;const auto e=padInput.update(g.wButtons,g.sThumbLX,g.sThumbLY,padClock.elapsed());
        if(menu){
            // Defer activation: a menu action may open a modal dialog or destroy the menu.
            if(e.pressed&pad::B){popup->close();return;}
            if(e.pressed&pad::A){QPointer<QMenu> target(popup);QTimer::singleShot(0,this,[target]{if(target&&QApplication::activePopupWidget()==target.data())sendKey(target.data(),Qt::Key_Return);});return;}
            if(e.move)sendKey(popup,arrowKey(e.move));return;
        }
        if(e.pressed&pad::Y){if(places->hasFocus())focusFiles();else focusPlaces();return;}
        if(e.pressed&(pad::B|pad::RB)){const int n=tabs->count();if(n>1)tabs->setCurrentIndex((active+n+((e.pressed&pad::B)?-1:1))%n);focusFiles();return;}
        if(e.pressed&pad::LB){goUp();focusFiles();return;}
        if(places->hasFocus()){
            if(e.pressed&pad::A){auto *i=places->currentItem();if(i){auto p=i->data(PathRole).toString();if(!p.isEmpty()){navigate(p);focusFiles();}}return;}
            if(e.move==pad::Right){focusFiles();return;}
            if(e.move==pad::Up||e.move==pad::Down){int row=places->currentRow(),step=e.move==pad::Up?-1:1;for(int i=row+step;i>=0&&i<places->count();i+=step)if(places->item(i)->flags()&Qt::ItemIsEnabled){places->setCurrentRow(i);break;}}return;
        }
        auto *v=fileView();if(!v)return;
        if(e.pressed&pad::A){const auto i=selection->currentIndex();if(i.isValid()){const QPersistentModelIndex target(i);const auto id=generation;QTimer::singleShot(0,this,[this,target,id]{if(id==generation&&target.isValid()&&isActiveWindow()&&!QApplication::activeModalWidget())open(target);});}return;}
        if(e.pressed&pad::X){const auto i=selection->currentIndex();if(i.isValid()){const QPersistentModelIndex target(i);const auto id=generation;QPointer<QAbstractItemView> view(v);QTimer::singleShot(0,this,[this,target,id,view]{if(view&&id==generation&&target.isValid()&&isActiveWindow()&&!QApplication::activeModalWidget()){view->scrollTo(target);context(view.data(),view->visualRect(target).center());}});}return;}
        if(e.move){if(!selection->currentIndex().isValid()){focusFiles();return;}v->setFocus();sendKey(v,arrowKey(e.move));}
    }
    void setupView(QAbstractItemView *v){
        v->setModel(proxy);auto *old=v->selectionModel();v->setSelectionModel(selection);if(old&&old!=selection)delete old;
        v->setSelectionMode(QAbstractItemView::ExtendedSelection);v->setSelectionBehavior(QAbstractItemView::SelectRows);v->setEditTriggers(QAbstractItemView::NoEditTriggers);v->setContextMenuPolicy(Qt::CustomContextMenu);v->setFrameShape(QFrame::NoFrame);
        connect(v,&QAbstractItemView::doubleClicked,this,[this](const QModelIndex&i){open(i);});connect(v,&QAbstractItemView::customContextMenuRequested,this,[this,v](const QPoint &p){context(v,p);});
        fileShortcut(v,"Ctrl+C",[this]{copy(false);});fileShortcut(v,"Ctrl+X",[this]{copy(true);});fileShortcut(v,"Ctrl+V",[this]{paste();});fileShortcut(v,"F2",[this]{rename();});fileShortcut(v,"Delete",[this]{remove();});fileShortcut(v,"Return",[this]{if(selection->currentIndex().isValid())open(selection->currentIndex());});
    }
    QIcon ico(const QString &k){if(!icons.contains(k))icons.insert(k,glyph(k,dark));return icons.value(k);}
    QString current()const{return histories.isEmpty()?QDir::homePath():histories[active].path();}
    void view(bool iconMode){
        if((iconMode&&grid)||(!iconMode&&details)){stack->currentWidget()->setFocus();return;}
        // Only the visible view owns layout/geometry caches. Keep the shared selection.
        if(auto *old=stack->currentWidget()){stack->removeWidget(old);delete old;grid=nullptr;details=nullptr;}
        if(iconMode){
            grid=new QListView;grid->setViewMode(QListView::IconMode);grid->setResizeMode(QListView::Adjust);grid->setMovement(QListView::Static);grid->setWrapping(true);grid->setWordWrap(true);grid->setIconSize(QSize(54,54));grid->setGridSize(QSize(116,104));grid->setUniformItemSizes(true);grid->setSpacing(3);grid->setLayoutMode(QListView::Batched);grid->setBatchSize(128);setupView(grid);stack->addWidget(grid);
        }else{
            details=new QTreeView;details->setRootIsDecorated(false);details->setItemsExpandable(false);details->setUniformRowHeights(true);details->setAlternatingRowColors(true);details->setIconSize(QSize(22,22));setupView(details);
            details->header()->setSectionResizeMode(0,QHeaderView::Stretch);details->header()->resizeSection(1,105);details->header()->resizeSection(2,95);details->header()->resizeSection(3,146);details->header()->setSortIndicator(sortColumn,sortOrder);details->setSortingEnabled(true);
            connect(details->header(),&QHeaderView::sortIndicatorChanged,this,[this](int c,Qt::SortOrder o){sortColumn=c;sortOrder=o;});stack->addWidget(details);
        }
        gridButton->setChecked(iconMode);listButton->setChecked(!iconMode);if(!testing)settings.setValue("grid",iconMode);stack->currentWidget()->setFocus();
    }
    void toggleTheme(){dark=!dark;settings.setValue("dark",dark);applyTheme();}
    void applyTheme(){icons.clear();QString bg=dark?"#1c2028":"#f7f9fc",side=dark?"#242a34":"#edf1f7",bar=dark?"#252b35":"#e7edf5",fg=dark?"#e5eaf2":"#233046",muted=dark?"#a2afc3":"#61718a",line=dark?"#363f4d":"#d7e0eb",hover=dark?"#313c4b":"#e0e9f6",sel=dark?"#244c73":"#cbe4ff";
        QPalette p;p.setColor(QPalette::Window,QColor(bg));p.setColor(QPalette::Base,QColor(bg));p.setColor(QPalette::AlternateBase,QColor(side));p.setColor(QPalette::Text,QColor(fg));p.setColor(QPalette::WindowText,QColor(fg));p.setColor(QPalette::Button,QColor(bar));p.setColor(QPalette::ButtonText,QColor(fg));p.setColor(QPalette::Highlight,QColor(sel));p.setColor(QPalette::HighlightedText,QColor(fg));p.setColor(QPalette::PlaceholderText,QColor(muted));qApp->setPalette(p);
        setStyleSheet(QString(R"(
QWidget {color:%1;background:%2;font-family:'Segoe UI';font-size:12px;}
#toolbar,#tabrow,#footer {background:%3;}
#toolbar {border-bottom:1px solid %4;}
#footer {border-top:1px solid %4;}
#footer QLabel {color:%5;background:transparent;}
#sidebar,#sidebar QListWidget {background:%6;}
#heading {font-size:17px;font-weight:600;}
QToolButton {border:1px solid transparent;border-radius:6px;background:transparent;}
QToolButton:hover {background:%7;}
QToolButton:checked {background:%8;border-color:#4389ca;}
QToolButton:disabled {color:%5;}
QToolButton::menu-indicator {image:none;}
QLineEdit {background:%2;border:1px solid %4;border-radius:7px;padding:7px 9px;selection-background-color:%8;}
QLineEdit:focus {border-color:#4da4f0;}
QListWidget::item {padding:5px 6px;border-radius:6px;min-height:23px;}
QListView::item:hover,QTreeView::item:hover {background:%7;}
QListView::item:selected,QTreeView::item:selected {background:%8;color:%1;}
QListView::item {border-radius:7px;}
QTreeView::item {min-height:30px;}
QHeaderView::section {background:%3;color:%5;border:none;border-bottom:1px solid %4;padding:7px;}
QTabBar::tab {background:%6;color:%5;border:1px solid %4;border-bottom:none;padding:8px 15px;min-width:86px;max-width:180px;border-top-left-radius:7px;border-top-right-radius:7px;}
QTabBar::tab:selected {background:%2;color:%1;border-top:2px solid #4da4f0;}
QTabBar::tab:hover {background:%7;}
QToolButton#tabClose {background:transparent;border:1px solid transparent;border-radius:5px;padding:0;}
QToolButton#tabClose:hover {background:%7;border-color:%4;}
QToolButton#tabClose:pressed {background:%8;}
QListWidget:focus,QListView:focus,QTreeView:focus {border:1px solid #4389ca;}
QMenu {background:%6;border:1px solid %4;padding:5px;}
QMenu::item {padding:7px 24px;border-radius:4px;}
QMenu::item:selected {background:%8;}
QMenu::separator {height:1px;background:%4;margin:4px;}
QPushButton {background:%3;border:1px solid %4;border-radius:5px;padding:7px 14px;}
QPushButton:hover {background:%7;}
QScrollBar:vertical {width:10px;background:%2;margin:0;}
QScrollBar::handle:vertical {background:%4;border-radius:4px;min-height:24px;}
QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical {height:0;}
QSplitter::handle {background:%4;}
)").arg(fg,bg,bar,line,muted,side,hover,sel));
        for(auto *b:findChildren<QToolButton*>()){auto k=b->property("glyph").toString();if(!k.isEmpty())b->setIcon(ico(k));}
        setWindowIcon(ico("folder"));themeAction->setChecked(dark);populatePlaces();model->setDark(dark);
    }
    void populatePlaces(){
        places->clear();
        auto section=[this](QString s){auto *i=new QListWidgetItem(s,places);i->setFlags(Qt::NoItemFlags);QFont f=i->font();f.setBold(true);f.setPointSizeF(9);i->setFont(f);};
        auto item=[this](QString s,QString p,QString icon){if(p.isEmpty())return;auto *i=new QListWidgetItem(ico(icon),s,places);i->setData(PathRole,cleanLocation(p));i->setToolTip(native(p));};
        item("Início",QDir::homePath(),"home");
        item("Desktop",QStandardPaths::writableLocation(QStandardPaths::DesktopLocation),"desktop");
        item("Documentos",QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation),"documents");
        section("  UNIDADES");
        const uint32_t mask=rf_drives();
        for(int n=0;n<26;++n){if(mask&(uint32_t(1)<<n)){QString p=QString(QChar(ushort('A'+n)))+":/";item("Unidade ("+p.left(2)+")",p,"drive");}}
        highlightPlace();
    }
    void highlightPlace(){places->clearSelection();for(int i=0;i<places->count();++i){auto *it=places->item(i);if(it->data(PathRole).toString().compare(current(),Qt::CaseInsensitive)==0){it->setSelected(true);break;}}}
    void addTab(QString p){QSignalBlocker b(tabs);p=cleanLocation(p);histories.append({{p},0});active=histories.size()-1;tabs->addTab(label(p));installTabClose(active);updateTabClose();tabs->setCurrentIndex(active);reload();}
    void closeTab(int i){if(histories.size()<=1||i<0||i>=histories.size())return;QSignalBlocker b(tabs);histories.removeAt(i);tabs->removeTab(i);updateTabClose();if(i<active)--active;else if(i==active)active=qMin(i,int(histories.size()-1));tabs->setCurrentIndex(active);reload();}
    void navigate(QString p){p=cleanLocation(p);auto &t=histories[active];if(t.path()!=p){while(t.paths.size()>t.index+1)t.paths.removeLast();t.paths<<p;t.index++;if(t.paths.size()>128){t.paths.removeFirst();--t.index;}}reload();}
    void goUp(){const auto p=current();if(driveRoot(p)||p=="/")return;auto parent=cleanLocation(QFileInfo(p).path());if(parent!=p&&!parent.isEmpty()&&parent!=".")navigate(parent);}
    void step(int n){auto &t=histories[active];if(t.index+n>=0&&t.index+n<t.paths.size()){t.index+=n;reload();}}
    void reload(){
        if(histories.isEmpty())return;
        QString p=current();auto &t=histories[active];
        address->setText(native(p));heading->setText(label(p));tabs->setTabText(active,label(p));tabs->setTabToolTip(active,native(p));setWindowTitle("Rusfile Manager — "+native(p));
        back->setEnabled(t.index>0);forward->setEnabled(t.index+1<t.paths.size());up->setEnabled(!driveRoot(p)&&p!="/");
        ++generation;
        latest->store(generation,std::memory_order_relaxed);
        diskRequest = 0;
        scanPending = true;
        activeScan = -1;
        scanClock.start();
        scanError.clear();highlightPlace();model->replace(p);search->clear();updateStatus();space->clear();
        startScan();
        if (readTimer.interval() != ReadPollMs) readTimer.setInterval(ReadPollMs);
        if (scanPending && !readTimer.isActive()) readTimer.start();
    }
    void startScan() {
        // A request stuck in FindFirstFileW must leave a slot for another folder.
        for (int i = 0; i < int(scans.size()); ++i) {
            if (scans[i].running()) continue;
            if (scans[i].start([p=current(), h=hidden, token=latest, id=generation]{
                return scan(p, h, token, id);
            })) {
                activeScan = i;
            } else {
                scanPending = false;
                scanError = "Não foi possível iniciar a leitura da pasta.";
                updateStatus();
            }
            return;
        }
    }

    void pollReads() {
        if (scanPending) {
            std::optional<Scan> result;
            if (activeScan >= 0 && scans[activeScan].take(result)) {
                activeScan = -1;
                scanPending = false;
                if (result) {
                    if (result->error.isEmpty() || !result->entries.isEmpty()) diskRequest = generation;
                    populate(current(), std::move(*result));
                } else {
                    scanError = "A leitura da pasta falhou.";
                    updateStatus();
                }
            } else if (activeScan < 0) {
                startScan();
            }
            if (scanPending && scanClock.elapsed() >= ReadTimeoutMs && readTimer.interval() != SlowReadPollMs) {
                readTimer.setInterval(SlowReadPollMs);
                updateStatus();
            }
        }

        std::optional<QString> freeSpace;
        if (activeDisk && diskRead.take(freeSpace)) {
            if (activeDisk == generation && freeSpace) space->setText(*freeSpace);
            activeDisk = 0;
        } else if (activeDisk && diskClock.elapsed() >= ReadTimeoutMs) {
            activeDisk = 0;
        }
        if (diskRequest == generation && diskRequest && !diskRead.running()) {
            if (diskRead.start([p=native(current())] {
                uint64_t bytes = 0;
                return rf_disk_free(u16(p), &bytes) == 0 ? QString("Livre: ") + sizeText(bytes) : QString();
            })) {
                activeDisk = diskRequest;
                diskClock.start();
            }
            diskRequest = 0;
        }
        if (!scanPending && !activeDisk) readTimer.stop();
    }
    void populate(const QString &p,Scan r){
        if(!r.error.isEmpty())scanError=(r.entries.isEmpty()?QString("Não foi possível abrir: "):QString("Leitura incompleta: "))+r.error;
        model->replace(p,std::move(r.entries));updateStatus();
    }
    // Merge selected row ranges: no temporary QModelIndex for every cell or duplicate paths.
    QVector<QPair<int,int>> selectedRanges()const{
        QVector<QPair<int,int>> ranges,merged;for(const auto &r:selection->selection())if(r.isValid())ranges.append({r.top(),r.bottom()});
        std::sort(ranges.begin(),ranges.end());for(auto r:ranges){if(merged.isEmpty()||r.first>merged.last().second+1)merged.append(r);else merged.last().second=qMax(merged.last().second,r.second);}return merged;
    }
    QStringList selected()const{QStringList out;for(auto r:selectedRanges())for(int row=r.first;row<=r.second;++row){auto p=proxy->index(row,0).data(PathRole).toString();if(!p.isEmpty())out<<p;}return out;}
    void updateStatus(){
        if (!status) return;
        if (scanPending) {
            status->setText(scanClock.elapsed() < ReadTimeoutMs ? "Carregando…"
                    : "A pasta está demorando a responder. Você pode abrir outra.");
            return;
        }
        if (!scanError.isEmpty()) {
            status->setText(scanError);
            return;
        }
        qsizetype n = 0;
        for (auto range : selectedRanges()) n += range.second - range.first + 1;
        status->setText(QString::number(proxy->rowCount()) + " itens"
                + (n ? "  •  " + QString::number(n) + " selecionados" : "")
                + (busy ? "  •  Operação em andamento…" : ""));
    }
    void open(QModelIndex i){i=i.siblingAtColumn(0);auto p=i.data(PathRole).toString();if(p.isEmpty())return;if(i.data(DirRole).toBool()){navigate(p);return;}if(QFileInfo(p).suffix().compare("exe",Qt::CaseInsensitive)==0){if(!QProcess::startDetached(native(p),{},native(QFileInfo(p).absolutePath())))QMessageBox::warning(this,"Falha ao abrir",native(p));}else if(!QDesktopServices::openUrl(QUrl::fromLocalFile(p)))QMessageBox::warning(this,"Falha ao abrir",native(p));}
    void copy(bool move){if(busy)return;clipboard=selected();cut=move;if(clipboard.isEmpty())return;auto *mime=new QMimeData;QList<QUrl> urls;for(auto p:clipboard)urls<<QUrl::fromLocalFile(p);mime->setUrls(urls);mime->setData("application/x-rusfile-cut",move?"1":"0");QApplication::clipboard()->setMimeData(mime);status->setText(QString::number(clipboard.size())+(move?" itens recortados":" itens copiados"));}
    void paste(){if(busy)return;QStringList paths;auto *mime=QApplication::clipboard()->mimeData();bool move=false;if(mime&&mime->hasUrls()){for(auto u:mime->urls())if(u.isLocalFile())paths<<QDir::cleanPath(u.toLocalFile());move=mime->data("application/x-rusfile-cut")=="1"&&paths==clipboard&&cut;}if(paths.isEmpty())return;QVector<Job> jobs;for(auto p:paths)jobs.append({move?2u:1u,p,QDir(current()).filePath(label(p))});startJobs(jobs,move);}
    bool validName(QString n){return !n.isEmpty()&&n!="."&&n!=".."&&!n.contains(QRegularExpression(R"([\\/:*?"<>|\x00-\x1f])"))&&!n.endsWith('.')&&!n.endsWith(' ');}
    void newFolder(){if(busy)return;bool ok=false;auto n=QInputDialog::getText(this,"Nova pasta","Nome:",QLineEdit::Normal,"Nova pasta",&ok);if(!ok)return;if(!validName(n)){QMessageBox::warning(this,"Nome inválido","Use um nome de pasta válido.");return;}startJobs({{4,QDir(current()).filePath(n),{}}});}
    void rename(){if(busy)return;auto paths=selected();if(paths.size()!=1)return;auto p=paths.first();bool ok=false;auto n=QInputDialog::getText(this,"Renomear","Novo nome:",QLineEdit::Normal,label(p),&ok);if(!ok||n==label(p))return;if(!validName(n)){QMessageBox::warning(this,"Nome inválido","Use um nome válido.");return;}startJobs({{5,p,QDir(QFileInfo(p).absolutePath()).filePath(n)}});}
    void remove(){if(busy)return;auto paths=selected();if(paths.isEmpty())return;if(QMessageBox::question(this,"Excluir permanentemente",QString("Excluir %1 item(ns) permanentemente?\nNão há lixeira nesta versão.").arg(paths.size()),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;QVector<Job> jobs;for(auto p:paths)jobs.append({3,p,{}});startJobs(jobs);}
    void startJobs(QVector<Job> jobs,bool moving=false){if(busy||jobs.isEmpty())return;busy=true;updateStatus();auto *w=new QFutureWatcher<JobResult>(this);connect(w,&QFutureWatcher<JobResult>::finished,this,[this,w,moving]{auto r=w->result();w->deleteLater();busy=false;if(moving){for(auto p:r.done)clipboard.removeAll(p);auto *mime=QApplication::clipboard()->mimeData();if(mime&&mime->data("application/x-rusfile-cut")=="1"){if(clipboard.isEmpty())QApplication::clipboard()->clear();else{auto *updated=new QMimeData;QList<QUrl> urls;for(auto p:clipboard)urls<<QUrl::fromLocalFile(p);updated->setUrls(urls);updated->setData("application/x-rusfile-cut","1");QApplication::clipboard()->setMimeData(updated);}}}if(!r.error.isEmpty())QMessageBox::warning(this,"Operação incompleta",r.error+"\nItens já processados foram mantidos; verifique origem e destino.");reload();});w->setFuture(QtConcurrent::run(&jobPool,[jobs=std::move(jobs)]{return runJobs(jobs);}));}
    void context(QAbstractItemView *v,QPoint p){auto i=v->indexAt(p);if(i.isValid()&&!selection->isSelected(i.siblingAtColumn(0))){selection->clearSelection();selection->select(i,QItemSelectionModel::Select|QItemSelectionModel::Rows);selection->setCurrentIndex(i,QItemSelectionModel::NoUpdate);}if(!i.isValid())selection->clearSelection();QMenu m(this);auto paths=selected();if(!paths.isEmpty()){m.addAction("Abrir",this,[this,i]{open(i);});if(paths.size()==1&&i.siblingAtColumn(0).data(DirRole).toBool())m.addAction("Abrir em nova aba",this,[this,paths]{addTab(paths.first());});m.addSeparator();m.addAction("Copiar",this,[this]{copy(false);});m.addAction("Recortar",this,[this]{copy(true);});m.addAction("Renomear",this,[this]{rename();})->setEnabled(!busy&&paths.size()==1);m.addAction("Excluir",this,[this]{remove();})->setEnabled(!busy);m.addSeparator();}m.addAction("Colar",this,[this]{paste();})->setEnabled(!busy&&QApplication::clipboard()->mimeData()&&QApplication::clipboard()->mimeData()->hasUrls());m.addAction("Nova pasta",this,[this]{newFolder();})->setEnabled(!busy);m.addAction("Atualizar",this,[this]{reload();});m.exec(v->viewport()->mapToGlobal(p));}
};
int main(int argc,char **argv){QApplication app(argc,argv);QPixmapCache::setCacheLimit(2048);QApplication::setStyle("Fusion");app.setApplicationName("Rusfile Manager");app.setOrganizationName("Rusfile");if(app.arguments().contains("--model-test")){Window w(true);return w.testModelAndViews();}if(app.arguments().contains("--smoke-test")){Window w;w.show();QTimer::singleShot(1500,&app,&QCoreApplication::quit);return app.exec();}Window window;window.show();return app.exec();}
