#include <QtWidgets>
#include <QtConcurrent/QtConcurrentRun>
#include <QFutureWatcher>
#include <QDesktopServices>
#include <QProcess>
#include <algorithm>
#include "core.h"

namespace {
const int PathRole=Qt::UserRole+1, DirRole=Qt::UserRole+2, SortRole=Qt::UserRole+3;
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
    for(int sz:{20,32,48,64,96}){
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
struct Entry{QString name,path;uint32_t flags;quint64 size;qint64 modified;};
struct Scan{QVector<Entry> entries;QString error;};
void appendEntry(void *ctx,const char16_t *n,const char16_t *p,uint32_t f,uint64_t z,int64_t t){static_cast<Scan*>(ctx)->entries.append({from16(n),QDir::fromNativeSeparators(from16(p)),f,z,t});}
Scan scan(QString p,bool hidden){Scan result;char16_t err[1024]={};if(rf_list(u16(native(p)),hidden,appendEntry,&result,err,1024))result.error=from16(err);return result;}
struct Job{uint32_t op;QString source,dest;};
struct JobResult{QString error;QStringList done;};
JobResult runJobs(QVector<Job> jobs){JobResult r;for(const auto &j:jobs){char16_t err[1024]={};QString a=native(j.source),b=native(j.dest);if(rf_operation(j.op,u16(a),b.isEmpty()?nullptr:u16(b),err,1024)){r.error=label(j.source)+": "+from16(err);break;}r.done<<j.source;}return r;}
struct Tab{QStringList paths;int index=0;QString path()const{return paths.at(index);}};
class SortFilter:public QSortFilterProxyModel{
public:using QSortFilterProxyModel::QSortFilterProxyModel;
protected:bool lessThan(const QModelIndex &a,const QModelIndex &b)const override{
    auto x=a.siblingAtColumn(0),y=b.siblingAtColumn(0);bool ad=x.data(DirRole).toBool(),bd=y.data(DirRole).toBool();
    if(ad!=bd)return sortOrder()==Qt::AscendingOrder?ad:!ad;
    if(a.column()==2||a.column()==3)return a.data(SortRole).toULongLong()<b.data(SortRole).toULongLong();
    return QString::localeAwareCompare(a.data().toString().toCaseFolded(),b.data().toString().toCaseFolded())<0;
}
};
}
class Window:public QMainWindow{
    QStandardItemModel *model;SortFilter *proxy;QListView *grid;QTreeView *details;QStackedWidget *stack;QItemSelectionModel *selection;
    QListWidget *places;QTabBar *tabs;QLineEdit *address,*search;QLabel *status,*space,*heading;QToolButton *back,*forward,*up,*refresh,*gridButton,*listButton,*themeButton,*newButton,*moreButton,*plusButton;
    QVector<Tab> histories;QStringList clipboard;bool cut=false,hidden=false,dark=true,busy=false;quint64 generation=0;int active=0;
    QString scanError; QHash<QString,QIcon> icons;QAction *hiddenAction,*themeAction;QMenu *options;QSettings settings;
public:
    Window():settings(QSettings::IniFormat,QSettings::UserScope,"Rusfile","Rusfile Manager"){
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
        auto *side=new QWidget;side->setObjectName("sidebar");auto *sl=new QVBoxLayout(side);sl->setContentsMargins(10,14,10,8);sl->setSpacing(8);auto *brand=new QLabel("RUSFILE  /  MANAGER");brand->setObjectName("brand");sl->addWidget(brand);places=new QListWidget;places->setFrameShape(QFrame::NoFrame);places->setIconSize(QSize(21,21));places->setSpacing(1);sl->addWidget(places,1);side->setMinimumWidth(142);split->addWidget(side);
        auto *right=new QWidget;auto *rl=new QVBoxLayout(right);rl->setContentsMargins(0,0,0,0);rl->setSpacing(0);split->addWidget(right);split->setStretchFactor(1,1);split->setSizes({204,836});
        auto *tabrow=new QWidget;tabrow->setObjectName("tabrow");auto *tl=new QHBoxLayout(tabrow);tl->setContentsMargins(10,5,10,0);tl->setSpacing(5);tabs=new QTabBar;tabs->setTabsClosable(true);tabs->setExpanding(false);tabs->setElideMode(Qt::ElideRight);tabs->setUsesScrollButtons(true);tl->addWidget(tabs,1);plusButton=button(tl,"plus","Nova aba",[this]{addTab(current());});rl->addWidget(tabrow);
        auto *head=new QWidget;auto *hl=new QHBoxLayout(head);hl->setContentsMargins(18,10,12,8);heading=new QLabel;heading->setObjectName("heading");hl->addWidget(heading,1);rl->addWidget(head);
        model=new QStandardItemModel(this);model->setHorizontalHeaderLabels({"Nome","Tipo","Tamanho","Modificado"});proxy=new SortFilter(this);proxy->setSourceModel(model);proxy->setFilterKeyColumn(0);proxy->setFilterCaseSensitivity(Qt::CaseInsensitive);proxy->setDynamicSortFilter(true);proxy->sort(0);
        selection=new QItemSelectionModel(proxy,this);stack=new QStackedWidget;grid=new QListView;details=new QTreeView;grid->setViewMode(QListView::IconMode);grid->setResizeMode(QListView::Adjust);grid->setMovement(QListView::Static);grid->setWrapping(true);grid->setWordWrap(true);grid->setIconSize(QSize(54,54));grid->setGridSize(QSize(116,104));grid->setUniformItemSizes(true);grid->setSpacing(3);
        details->setRootIsDecorated(false);details->setItemsExpandable(false);details->setUniformRowHeights(true);details->setAlternatingRowColors(true);details->setSortingEnabled(true);details->setIconSize(QSize(22,22));
        for(auto *v:{static_cast<QAbstractItemView*>(grid),static_cast<QAbstractItemView*>(details)}){v->setModel(proxy);v->setSelectionModel(selection);v->setSelectionMode(QAbstractItemView::ExtendedSelection);v->setSelectionBehavior(QAbstractItemView::SelectRows);v->setEditTriggers(QAbstractItemView::NoEditTriggers);v->setContextMenuPolicy(Qt::CustomContextMenu);v->setFrameShape(QFrame::NoFrame);connect(v,&QAbstractItemView::doubleClicked,this,[this](const QModelIndex&i){open(i);});connect(v,&QAbstractItemView::customContextMenuRequested,this,[this,v](const QPoint &p){context(v,p);});}
        details->header()->setSectionResizeMode(0,QHeaderView::Stretch);details->header()->resizeSection(1,105);details->header()->resizeSection(2,95);details->header()->resizeSection(3,146);details->sortByColumn(0,Qt::AscendingOrder);stack->addWidget(grid);stack->addWidget(details);rl->addWidget(stack,1);
        auto *foot=new QWidget;foot->setObjectName("footer");auto *fl=new QHBoxLayout(foot);fl->setContentsMargins(16,7,16,7);status=new QLabel;space=new QLabel;fl->addWidget(status,1);fl->addWidget(space);outer->addWidget(foot);
        options=new QMenu(this);options->addAction("Nova aba",this,[this]{addTab(current());});options->addAction("Nova pasta",this,[this]{newFolder();});options->addSeparator();hiddenAction=options->addAction("Mostrar arquivos ocultos",this,[this]{hidden=hiddenAction->isChecked();settings.setValue("hidden",hidden);reload();});hiddenAction->setCheckable(true);hiddenAction->setChecked(hidden);themeAction=options->addAction("Tema escuro",this,[this]{toggleTheme();});themeAction->setCheckable(true);options->addSeparator();options->addAction("Sobre",this,[this]{QMessageBox::about(this,"Rusfile Manager","Rusfile Manager 0.2 — Qt Widgets + Rust\nQt "+QString(qVersion())+"\nInterface raster, executável estático.");});moreButton->setMenu(options);moreButton->setPopupMode(QToolButton::InstantPopup);
        connect(tabs,&QTabBar::currentChanged,this,[this](int i){if(i>=0&&i<histories.size()){active=i;reload();}});connect(tabs,&QTabBar::tabCloseRequested,this,[this](int i){closeTab(i);});connect(places,&QListWidget::itemClicked,this,[this](QListWidgetItem *i){auto p=i->data(PathRole).toString();if(!p.isEmpty())navigate(p);});connect(selection,&QItemSelectionModel::selectionChanged,this,[this]{updateStatus();});
        shortcut("Alt+Left",[this]{step(-1);});shortcut("Alt+Right",[this]{step(1);});shortcut("Alt+Up",[this]{goUp();});shortcut("F5",[this]{reload();});shortcut("Ctrl+L",[this]{address->setFocus();address->selectAll();});shortcut("Ctrl+F",[this]{search->setFocus();search->selectAll();});shortcut("Ctrl+T",[this]{addTab(current());});shortcut("Ctrl+W",[this]{closeTab(active);});shortcut("Ctrl+H",[this]{hidden=!hidden;hiddenAction->setChecked(hidden);settings.setValue("hidden",hidden);reload();});shortcut("Ctrl+Shift+N",[this]{newFolder();});fileShortcut("Ctrl+C",[this]{if(fileFocus())copy(false);});fileShortcut("Ctrl+X",[this]{if(fileFocus())copy(true);});fileShortcut("Ctrl+V",[this]{if(fileFocus())paste();});fileShortcut("F2",[this]{if(fileFocus())rename();});fileShortcut("Delete",[this]{if(fileFocus())remove();});fileShortcut("Return",[this]{if(fileFocus()&&selection->currentIndex().isValid())open(selection->currentIndex());});
        // Text fields keep native copy/paste and enter handling; the file shortcuts are scoped below.
        applyTheme();view(settings.value("grid",true).toBool());addTab(QDir::homePath());
    }
protected:void closeEvent(QCloseEvent *event)override{if(busy){QMessageBox::information(this,"Operação em andamento","Aguarde a operação de arquivos terminar antes de fechar.");event->ignore();}else{settings.sync();event->accept();}}
private:
    template<class F>QToolButton *button(QHBoxLayout *l,const QString &id,const QString &tip,F f){auto *b=new QToolButton;b->setProperty("glyph",id);b->setToolTip(tip);b->setAccessibleName(tip);b->setIconSize(QSize(21,21));b->setFixedSize(35,34);connect(b,&QToolButton::clicked,this,f);l->addWidget(b);return b;}
    template<class F>void shortcut(const QString &key,F f){auto *s=new QShortcut(QKeySequence(key),this);connect(s,&QShortcut::activated,this,f);}
    template<class F>void fileShortcut(const QString &key,F f){for(auto *v:{static_cast<QWidget*>(grid),static_cast<QWidget*>(details)}){auto *s=new QShortcut(QKeySequence(key),v);s->setContext(Qt::WidgetWithChildrenShortcut);connect(s,&QShortcut::activated,this,f);}}
    bool fileFocus()const{auto *w=QApplication::focusWidget();return w&&(w==grid||w==details||grid->isAncestorOf(w)||details->isAncestorOf(w));}
    QIcon ico(const QString &k){if(!icons.contains(k))icons.insert(k,glyph(k,dark));return icons.value(k);}
    QString current()const{return histories.isEmpty()?QDir::homePath():histories[active].path();}
    void view(bool iconMode){stack->setCurrentIndex(iconMode?0:1);gridButton->setChecked(iconMode);listButton->setChecked(!iconMode);settings.setValue("grid",iconMode);stack->currentWidget()->setFocus();}
    void toggleTheme(){dark=!dark;settings.setValue("dark",dark);applyTheme();}
    void applyTheme(){icons.clear();QString bg=dark?"#1c2028":"#f7f9fc",side=dark?"#242a34":"#edf1f7",bar=dark?"#252b35":"#e7edf5",fg=dark?"#e5eaf2":"#233046",muted=dark?"#a2afc3":"#61718a",line=dark?"#363f4d":"#d7e0eb",hover=dark?"#313c4b":"#e0e9f6",sel=dark?"#244c73":"#cbe4ff";
        QPalette p;p.setColor(QPalette::Window,QColor(bg));p.setColor(QPalette::Base,QColor(bg));p.setColor(QPalette::AlternateBase,QColor(side));p.setColor(QPalette::Text,QColor(fg));p.setColor(QPalette::WindowText,QColor(fg));p.setColor(QPalette::Button,QColor(bar));p.setColor(QPalette::ButtonText,QColor(fg));p.setColor(QPalette::Highlight,QColor(sel));p.setColor(QPalette::HighlightedText,QColor(fg));p.setColor(QPalette::PlaceholderText,QColor(muted));qApp->setPalette(p);
        setStyleSheet(QString(R"(
QWidget {color:%1;background:%2;font-family:'Segoe UI';font-size:12px;}
#toolbar,#tabrow,#footer {background:%3;}
#toolbar {border-bottom:1px solid %4;}
#footer {border-top:1px solid %4;}
#footer QLabel,#brand {color:%5;background:transparent;}
#sidebar,#sidebar QListWidget {background:%6;}
#brand {font-size:10px;font-weight:700;letter-spacing:1px;padding:4px;}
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
        setWindowIcon(ico("folder"));themeAction->setChecked(dark);populatePlaces();for(int i=0;i<model->rowCount();++i){auto *item=model->item(i);item->setIcon(ico(kind(item->data(PathRole).toString(),item->data(DirRole).toBool())));}
    }
    QString kind(const QString &p,bool dir){if(dir)return "folder";auto e=QFileInfo(p).suffix().toLower();if(QStringList{"exe","msi","bat","cmd"}.contains(e))return "exe";if(QStringList{"zip","rar","7z","tar","gz"}.contains(e))return "archive";if(QStringList{"jpg","jpeg","png","webp","bmp","gif"}.contains(e))return "image";if(QStringList{"mp3","wav","flac","ogg"}.contains(e))return "audio";return "file";}
    void populatePlaces(){
        places->clear();
        auto section=[this](QString s){auto *i=new QListWidgetItem(s,places);i->setFlags(Qt::NoItemFlags);QFont f=i->font();f.setBold(true);f.setPointSizeF(9);i->setFont(f);};
        auto item=[this](QString s,QString p,QString icon){if(p.isEmpty())return;auto *i=new QListWidgetItem(ico(icon),s,places);i->setData(PathRole,cleanLocation(p));i->setToolTip(native(p));};
        section("  FAVORITOS");
        item("Início",QDir::homePath(),"home");
        item("Desktop",QStandardPaths::writableLocation(QStandardPaths::DesktopLocation),"desktop");
        item("Documentos",QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation),"documents");
        section("  UNIDADES");
        const uint32_t mask=rf_drives();
        for(int n=0;n<26;++n){if(mask&(uint32_t(1)<<n)){QString p=QString(QChar(ushort('A'+n)))+":/";item("Unidade ("+p.left(2)+")",p,"drive");}}
        highlightPlace();
    }
    void highlightPlace(){places->clearSelection();for(int i=0;i<places->count();++i){auto *it=places->item(i);if(it->data(PathRole).toString().compare(current(),Qt::CaseInsensitive)==0){it->setSelected(true);break;}}}
    void addTab(QString p){QSignalBlocker b(tabs);p=cleanLocation(p);histories.append({{p},0});active=histories.size()-1;tabs->addTab(label(p));tabs->setCurrentIndex(active);reload();}
    void closeTab(int i){if(histories.size()<=1||i<0||i>=histories.size())return;QSignalBlocker b(tabs);histories.removeAt(i);tabs->removeTab(i);if(i<active)--active;else if(i==active)active=qMin(i,int(histories.size()-1));tabs->setCurrentIndex(active);reload();}
    void navigate(QString p){p=cleanLocation(p);auto &t=histories[active];if(t.path()!=p){while(t.paths.size()>t.index+1)t.paths.removeLast();t.paths<<p;t.index++;}reload();}
    void goUp(){const auto p=current();if(driveRoot(p)||p=="/")return;auto parent=cleanLocation(QFileInfo(p).path());if(parent!=p&&!parent.isEmpty()&&parent!=".")navigate(parent);}
    void step(int n){auto &t=histories[active];if(t.index+n>=0&&t.index+n<t.paths.size()){t.index+=n;reload();}}
    void reload(){
        if(histories.isEmpty())return;
        QString p=current();auto &t=histories[active];
        address->setText(native(p));heading->setText(label(p));tabs->setTabText(active,label(p));tabs->setTabToolTip(active,native(p));setWindowTitle("Rusfile Manager — "+native(p));
        back->setEnabled(t.index>0);forward->setEnabled(t.index+1<t.paths.size());up->setEnabled(!driveRoot(p)&&p!="/");
        scanError.clear();highlightPlace();search->clear();model->removeRows(0,model->rowCount());status->setText("Carregando…");space->clear();
        quint64 id=++generation;
        auto *w=new QFutureWatcher<Scan>(this);
        connect(w,&QFutureWatcher<Scan>::finished,this,[this,w,id,p]{
            auto r=w->result();w->deleteLater();if(id!=generation)return;
            const bool readable=r.error.isEmpty()||!r.entries.isEmpty();
            populate(std::move(r));
            if(!readable)return;
            // Disk queries can block on Wine mounts. Run independently of the GUI
            // and only after the directory contents have been displayed.
            auto *disk=new QFutureWatcher<QString>(this);
            connect(disk,&QFutureWatcher<QString>::finished,this,[this,disk,id]{auto text=disk->result();disk->deleteLater();if(id==generation)space->setText(text);});
            disk->setFuture(QtConcurrent::run([p]{uint64_t bytes=0;auto path=native(p);return rf_disk_free(u16(path),&bytes)==0?QString("Livre: ")+sizeText(bytes):QString();}));
        });
        w->setFuture(QtConcurrent::run([p,h=hidden]{return scan(p,h);}));
    }
    void populate(Scan r){proxy->setDynamicSortFilter(false);for(const auto &e:r.entries){bool dir=e.flags&1;auto *name=new QStandardItem(ico(kind(e.path,dir)),e.name);name->setData(e.path,PathRole);name->setData(dir,DirRole);name->setToolTip(native(e.path));QString type=dir?"Pasta":QFileInfo(e.path).suffix().toUpper();if(type.isEmpty())type="Arquivo";if(e.flags&2)type+=" (link)";auto *typeItem=new QStandardItem(type);auto *size=new QStandardItem(dir?"":sizeText(e.size));size->setData(QVariant::fromValue(e.size),SortRole);auto *date=new QStandardItem(e.modified?QDateTime::fromSecsSinceEpoch(e.modified).toLocalTime().toString("dd/MM/yyyy HH:mm"):QString());date->setData(QVariant::fromValue(quint64(e.modified)),SortRole);model->appendRow({name,typeItem,size,date});}proxy->setDynamicSortFilter(true);proxy->sort(details->header()->sortIndicatorSection(),details->header()->sortIndicatorOrder());updateStatus();if(!r.error.isEmpty()){scanError=(r.entries.isEmpty()?QString("Não foi possível abrir: "):QString("Leitura incompleta: "))+r.error;updateStatus();}}
    QStringList selected()const{QStringList out;for(auto i:selection->selectedIndexes()){auto p=i.siblingAtColumn(0).data(PathRole).toString();if(!p.isEmpty()&&!out.contains(p))out<<QDir::cleanPath(p);}return out;}
    void updateStatus(){if(!status)return;if(!scanError.isEmpty()){status->setText(scanError);return;}int n=selected().size();status->setText(QString::number(proxy->rowCount())+" itens"+(n?"  •  "+QString::number(n)+" selecionados":"")+(busy?"  •  Operação em andamento…":""));}
    void open(QModelIndex i){i=i.siblingAtColumn(0);auto p=i.data(PathRole).toString();if(p.isEmpty())return;if(i.data(DirRole).toBool()){navigate(p);return;}if(QFileInfo(p).suffix().compare("exe",Qt::CaseInsensitive)==0){if(!QProcess::startDetached(native(p),{},native(QFileInfo(p).absolutePath())))QMessageBox::warning(this,"Falha ao abrir",native(p));}else if(!QDesktopServices::openUrl(QUrl::fromLocalFile(p)))QMessageBox::warning(this,"Falha ao abrir",native(p));}
    void copy(bool move){if(busy)return;clipboard=selected();cut=move;if(clipboard.isEmpty())return;auto *mime=new QMimeData;QList<QUrl> urls;for(auto p:clipboard)urls<<QUrl::fromLocalFile(p);mime->setUrls(urls);mime->setData("application/x-rusfile-cut",move?"1":"0");QApplication::clipboard()->setMimeData(mime);status->setText(QString::number(clipboard.size())+(move?" itens recortados":" itens copiados"));}
    void paste(){if(busy)return;QStringList paths;auto *mime=QApplication::clipboard()->mimeData();bool move=false;if(mime&&mime->hasUrls()){for(auto u:mime->urls())if(u.isLocalFile())paths<<QDir::cleanPath(u.toLocalFile());move=mime->data("application/x-rusfile-cut")=="1"&&paths==clipboard&&cut;}if(paths.isEmpty())return;QVector<Job> jobs;for(auto p:paths)jobs.append({move?2u:1u,p,QDir(current()).filePath(label(p))});startJobs(jobs,move);}
    bool validName(QString n){return !n.isEmpty()&&n!="."&&n!=".."&&!n.contains(QRegularExpression(R"([\\/:*?"<>|\x00-\x1f])"))&&!n.endsWith('.')&&!n.endsWith(' ');}
    void newFolder(){if(busy)return;bool ok=false;auto n=QInputDialog::getText(this,"Nova pasta","Nome:",QLineEdit::Normal,"Nova pasta",&ok);if(!ok)return;if(!validName(n)){QMessageBox::warning(this,"Nome inválido","Use um nome de pasta válido.");return;}startJobs({{4,QDir(current()).filePath(n),{}}});}
    void rename(){if(busy)return;auto paths=selected();if(paths.size()!=1)return;auto p=paths.first();bool ok=false;auto n=QInputDialog::getText(this,"Renomear","Novo nome:",QLineEdit::Normal,label(p),&ok);if(!ok||n==label(p))return;if(!validName(n)){QMessageBox::warning(this,"Nome inválido","Use um nome válido.");return;}startJobs({{5,p,QDir(QFileInfo(p).absolutePath()).filePath(n)}});}
    void remove(){if(busy)return;auto paths=selected();if(paths.isEmpty())return;if(QMessageBox::question(this,"Excluir permanentemente",QString("Excluir %1 item(ns) permanentemente?\nNão há lixeira nesta versão.").arg(paths.size()),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;QVector<Job> jobs;for(auto p:paths)jobs.append({3,p,{}});startJobs(jobs);}
    void startJobs(QVector<Job> jobs,bool moving=false){if(busy||jobs.isEmpty())return;busy=true;updateStatus();auto *w=new QFutureWatcher<JobResult>(this);connect(w,&QFutureWatcher<JobResult>::finished,this,[this,w,moving]{auto r=w->result();w->deleteLater();busy=false;if(moving){for(auto p:r.done)clipboard.removeAll(p);auto *mime=QApplication::clipboard()->mimeData();if(mime&&mime->data("application/x-rusfile-cut")=="1"){if(clipboard.isEmpty())QApplication::clipboard()->clear();else{auto *updated=new QMimeData;QList<QUrl> urls;for(auto p:clipboard)urls<<QUrl::fromLocalFile(p);updated->setUrls(urls);updated->setData("application/x-rusfile-cut","1");QApplication::clipboard()->setMimeData(updated);}}}if(!r.error.isEmpty())QMessageBox::warning(this,"Operação incompleta",r.error+"\nItens já processados foram mantidos; verifique origem e destino.");reload();});w->setFuture(QtConcurrent::run([jobs]{return runJobs(jobs);}));}
    void context(QAbstractItemView *v,QPoint p){auto i=v->indexAt(p);if(i.isValid()&&!selection->isSelected(i.siblingAtColumn(0))){selection->clearSelection();selection->select(i,QItemSelectionModel::Select|QItemSelectionModel::Rows);selection->setCurrentIndex(i,QItemSelectionModel::NoUpdate);}if(!i.isValid())selection->clearSelection();QMenu m(this);auto paths=selected();if(!paths.isEmpty()){m.addAction("Abrir",this,[this,i]{open(i);});if(paths.size()==1&&i.siblingAtColumn(0).data(DirRole).toBool())m.addAction("Abrir em nova aba",this,[this,paths]{addTab(paths.first());});m.addSeparator();m.addAction("Copiar",this,[this]{copy(false);});m.addAction("Recortar",this,[this]{copy(true);});m.addAction("Renomear",this,[this]{rename();})->setEnabled(!busy&&paths.size()==1);m.addAction("Excluir",this,[this]{remove();})->setEnabled(!busy);m.addSeparator();}m.addAction("Colar",this,[this]{paste();})->setEnabled(!busy&&QApplication::clipboard()->mimeData()&&QApplication::clipboard()->mimeData()->hasUrls());m.addAction("Nova pasta",this,[this]{newFolder();})->setEnabled(!busy);m.addAction("Atualizar",this,[this]{reload();});m.exec(v->viewport()->mapToGlobal(p));}
};
int main(int argc,char **argv){QApplication app(argc,argv);QApplication::setStyle("Fusion");app.setApplicationName("Rusfile Manager");app.setOrganizationName("Rusfile");if(app.arguments().contains("--smoke-test")){Window w;w.show();QTimer::singleShot(1500,&app,&QCoreApplication::quit);return app.exec();}Window window;window.show();return app.exec();}
