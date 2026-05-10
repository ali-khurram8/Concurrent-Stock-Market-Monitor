// =====================================================================
//  Concurrent Stock Market Monitoring System
//  CS-2006 Operating Systems — Semester Project
//  Authors: Mohsin Hassan (24K-1005), Ali Khurram (24K-1000)
//
//  GUI: GTK 3 (modernized)
//  Threading: POSIX pthreads
//  Synchronization: mutex + cond vars + ticket fairness
// =====================================================================

#include <gtk/gtk.h>
#include <pthread.h>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string>

#include "StockDatabase.h"
#include "ThreadManager.h"
#include "Logger.h"

static const int MAX_READERS = 30;
static const int MAX_WRITERS = 10;

// =====================================================================
//  App state
// =====================================================================

struct AppState {
    StockDatabase* db;
    ThreadManager* tm;

    GtkWidget* window;

    // Controls
    GtkWidget* spinReaders;
    GtkWidget* spinWriters;
    GtkWidget* comboMode;
    GtkWidget* btnStart;
    GtkWidget* btnStop;

    // Stat value labels
    GtkWidget* lblActiveReaders;
    GtkWidget* lblActiveWriters;
    GtkWidget* lblWaitingReaders;
    GtkWidget* lblWaitingWriters;
    GtkWidget* lblTotalReads;
    GtkWidget* lblTotalWrites;
    GtkWidget* lblAvgReadWait;
    GtkWidget* lblAvgWriteWait;

    // Progress bars
    GtkWidget* pbActiveReaders;
    GtkWidget* pbActiveWriters;
    GtkWidget* pbWaitingReaders;
    GtkWidget* pbWaitingWriters;

    // Status bar
    GtkWidget* statusDot;
    GtkWidget* lblStatusState;
    GtkWidget* lblStatusMode;
    GtkWidget* lblStatusReaders;

    // Stock table
    GtkListStore* stockStore;

    // Log
    GtkWidget*    logView;
    GtkTextBuffer* logBuffer;
    GtkTextTag*   tagReader;
    GtkTextTag*   tagWriter;
    GtkTextTag*   tagSystem;
    GtkTextTag*   tagDefault;

    guint refreshTimerId;
};

static AppState A;

// =====================================================================
//  CSS
// =====================================================================

static void applyCss() {
    static const char* css =
        /* ── Base ── */
        "window {"
        "  background-color: #0a0e1a;"
        "  color: #e2e8f0;"
        "}"

        /* ── Header bar ── */
        "headerbar {"
        "  background: linear-gradient(135deg, #0f1629 0%, #1a2340 100%);"
        "  border-bottom: 1px solid #1e2d4a;"
        "  color: #e2e8f0;"
        "  min-height: 52px;"
        "  padding: 0 12px;"
        "}"
        "headerbar .title {"
        "  color: #60a5fa;"
        "  font-size: 14px;"
        "  font-weight: bold;"
        "  letter-spacing: 0.5px;"
        "}"
        "headerbar .subtitle {"
        "  color: #64748b;"
        "  font-size: 11px;"
        "}"

        /* ── Generic labels ── */
        "label { color: #e2e8f0; }"

        /* ── Section headings ── */
        ".section-title {"
        "  font-size: 11px;"
        "  font-weight: bold;"
        "  letter-spacing: 1.5px;"
        "  color: #475569;"
        "  text-transform: uppercase;"
        "}"

        /* ── Controls panel ── */
        ".controls-bar {"
        "  background: #0f1629;"
        "  border-bottom: 1px solid #1e2d4a;"
        "  padding: 10px 20px;"
        "}"
        ".ctrl-label {"
        "  font-size: 11px;"
        "  color: #94a3b8;"
        "  margin-bottom: 3px;"
        "}"
        "spinbutton {"
        "  background: #1e293b;"
        "  color: #e2e8f0;"
        "  border: 1px solid #334155;"
        "  border-radius: 6px;"
        "  min-width: 70px;"
        "}"
        "spinbutton entry {"
        "  background: transparent;"
        "  color: #e2e8f0;"
        "  border: none;"
        "}"
        "spinbutton button {"
        "  background: #1e293b;"
        "  color: #94a3b8;"
        "  border: none;"
        "  border-radius: 0;"
        "  padding: 2px 6px;"
        "  min-height: 0;"
        "  min-width: 0;"
        "}"
        "spinbutton button:hover {"
        "  background: #334155;"
        "  color: #e2e8f0;"
        "}"
        "combobox button {"
        "  background: #1e293b;"
        "  color: #e2e8f0;"
        "  border: 1px solid #334155;"
        "  border-radius: 6px;"
        "  padding: 6px 10px;"
        "  min-width: 180px;"
        "}"
        "combobox button:hover {"
        "  background: #263347;"
        "  border-color: #60a5fa;"
        "}"

        /* ── Buttons ── */
        ".btn-start {"
        "  background: linear-gradient(135deg, #1d4ed8 0%, #2563eb 100%);"
        "  color: white;"
        "  border: none;"
        "  border-radius: 8px;"
        "  padding: 9px 22px;"
        "  font-weight: bold;"
        "  font-size: 13px;"
        "  transition: background 200ms ease;"
        "}"
        ".btn-start:hover {"
        "  background: linear-gradient(135deg, #2563eb 0%, #3b82f6 100%);"
        "}"
        ".btn-start:disabled {"
        "  background: #1e293b;"
        "  color: #475569;"
        "}"
        ".btn-stop {"
        "  background: linear-gradient(135deg, #991b1b 0%, #b91c1c 100%);"
        "  color: white;"
        "  border: none;"
        "  border-radius: 8px;"
        "  padding: 9px 22px;"
        "  font-weight: bold;"
        "  font-size: 13px;"
        "  transition: background 200ms ease;"
        "}"
        ".btn-stop:hover {"
        "  background: linear-gradient(135deg, #b91c1c 0%, #dc2626 100%);"
        "}"
        ".btn-stop:disabled {"
        "  background: #1e293b;"
        "  color: #475569;"
        "}"

        /* ── Stat cards ── */
        ".stat-card {"
        "  background: #0f1629;"
        "  border: 1px solid #1e2d4a;"
        "  border-radius: 10px;"
        "  padding: 14px 16px;"
        "}"
        ".stat-card-label {"
        "  font-size: 11px;"
        "  color: #64748b;"
        "  letter-spacing: 0.5px;"
        "}"
        ".stat-val-blue  { font-size: 26px; font-weight: bold; color: #60a5fa; }"
        ".stat-val-green { font-size: 26px; font-weight: bold; color: #34d399; }"
        ".stat-val-red   { font-size: 26px; font-weight: bold; color: #f87171; }"
        ".stat-val-amber { font-size: 26px; font-weight: bold; color: #fbbf24; }"
        ".stat-val-small { font-size: 15px; font-weight: bold; color: #94a3b8; }"

        /* ── Progress bars ── */
        "progressbar {"
        "  min-height: 5px;"
        "}"
        "progressbar trough {"
        "  background: #1e293b;"
        "  border-radius: 4px;"
        "  min-height: 5px;"
        "}"
        "progressbar progress {"
        "  border-radius: 4px;"
        "  min-height: 5px;"
        "  transition: all 300ms ease;"
        "}"
        ".pb-green progress { background: #34d399; }"
        ".pb-red   progress { background: #f87171; }"
        ".pb-amber progress { background: #fbbf24; }"

        /* ── Stock table ── */
        "treeview {"
        "  background: #0a0e1a;"
        "  color: #cbd5e1;"
        "  border: none;"
        "  outline: none;"
        "}"
        "treeview:selected {"
        "  background: #1e3a5f;"
        "  color: #e2e8f0;"
        "}"
        "treeview header button {"
        "  background: #0f1629;"
        "  color: #64748b;"
        "  border: none;"
        "  border-bottom: 1px solid #1e2d4a;"
        "  border-right: 1px solid #1e2d4a;"
        "  font-size: 11px;"
        "  font-weight: bold;"
        "  letter-spacing: 0.8px;"
        "  padding: 8px 12px;"
        "  text-transform: uppercase;"
        "}"
        "treeview header button:hover {"
        "  background: #1e293b;"
        "  color: #94a3b8;"
        "}"

        /* ── Scrolled windows ── */
        "scrolledwindow {"
        "  background: transparent;"
        "  border: 1px solid #1e2d4a;"
        "  border-radius: 8px;"
        "}"
        "scrollbar {"
        "  background: transparent;"
        "  border: none;"
        "  min-width: 8px;"
        "  min-height: 8px;"
        "}"
        "scrollbar slider {"
        "  background: #334155;"
        "  border-radius: 4px;"
        "  min-width: 6px;"
        "  min-height: 6px;"
        "}"
        "scrollbar slider:hover { background: #475569; }"

        /* ── Log view ── */
        "textview {"
        "  background: #020408;"
        "  color: #94a3b8;"
        "  font-family: 'JetBrains Mono', 'Fira Code', 'Courier New', monospace;"
        "  font-size: 11px;"
        "  padding: 8px;"
        "}"
        "textview text {"
        "  background: #020408;"
        "  color: #94a3b8;"
        "}"

        /* ── Status bar ── */
        ".status-bar {"
        "  background: #060a14;"
        "  border-top: 1px solid #1e2d4a;"
        "  padding: 6px 20px;"
        "}"
        ".status-dot-run  { color: #34d399; font-size: 14px; }"
        ".status-dot-stop { color: #475569; font-size: 14px; }"
        ".status-text {"
        "  font-size: 11px;"
        "  color: #64748b;"
        "}"
        ".status-badge {"
        "  background: #1e293b;"
        "  border: 1px solid #334155;"
        "  border-radius: 4px;"
        "  padding: 1px 7px;"
        "  font-size: 11px;"
        "  font-weight: bold;"
        "  color: #60a5fa;"
        "}"

        /* ── Separator ── */
        "separator {"
        "  background: #1e2d4a;"
        "  min-height: 1px;"
        "  min-width: 1px;"
        "}"

        /* ── Paned ── */
        "paned {"
        "  background: #0a0e1a;"
        "}"
        "paned > separator {"
        "  background: #1e2d4a;"
        "  min-height: 4px;"
        "}"

        /* ── Notebook ── */
        "notebook {"
        "  background: #0a0e1a;"
        "}"
        "notebook header {"
        "  background: #0f1629;"
        "  border-bottom: 1px solid #1e2d4a;"
        "}"
        "notebook header tabs tab {"
        "  background: transparent;"
        "  color: #64748b;"
        "  border: none;"
        "  padding: 8px 16px;"
        "  font-size: 12px;"
        "}"
        "notebook header tabs tab:checked {"
        "  color: #60a5fa;"
        "  border-bottom: 2px solid #60a5fa;"
        "  background: transparent;"
        "}"
        "notebook header tabs tab:hover {"
        "  color: #94a3b8;"
        "  background: #1e293b;"
        "}"
    ;

    GtkCssProvider* prov = gtk_css_provider_new();
    gtk_css_provider_load_from_data(prov, css, -1, nullptr);
    gtk_style_context_add_provider_for_screen(
        gdk_screen_get_default(),
        GTK_STYLE_PROVIDER(prov),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(prov);
}

// =====================================================================
//  Style helpers
// =====================================================================

static void addClass(GtkWidget* w, const char* cls) {
    gtk_style_context_add_class(gtk_widget_get_style_context(w), cls);
}

static GtkWidget* hbox(int spacing) {
    return gtk_box_new(GTK_ORIENTATION_HORIZONTAL, spacing);
}
static GtkWidget* vbox(int spacing) {
    return gtk_box_new(GTK_ORIENTATION_VERTICAL, spacing);
}

// =====================================================================
//  Stock table columns
// =====================================================================

enum {
    COL_SYMBOL = 0,
    COL_NAME,
    COL_PRICE,
    COL_CHANGE,
    COL_VOLUME,
    COL_TREND,
    COL_FG,
    COL_BG,
    NUM_COLS
};

// =====================================================================
//  Log helpers
// =====================================================================

static void appendLogLine(const std::string& line) {
    GtkTextIter end;
    gtk_text_buffer_get_end_iter(A.logBuffer, &end);

    GtkTextTag* tag = A.tagDefault;
    if (line.find("INVESTOR") != std::string::npos)
        tag = A.tagReader;
    else if (line.find("MARKET FEED") != std::string::npos)
        tag = A.tagWriter;
    else if (line.find("lock") != std::string::npos
          || line.find("Lock") != std::string::npos
          || line.find("shutdown") != std::string::npos
          || line.find("started") != std::string::npos)
        tag = A.tagSystem;

    std::string l = line + "\n";
    gtk_text_buffer_insert_with_tags(A.logBuffer, &end, l.c_str(), -1, tag, nullptr);

    // Auto-scroll to bottom
    gtk_text_buffer_get_end_iter(A.logBuffer, &end);
    gtk_text_buffer_place_cursor(A.logBuffer, &end);
    GtkTextMark* mark = gtk_text_buffer_get_insert(A.logBuffer);
    gtk_text_view_scroll_to_mark(GTK_TEXT_VIEW(A.logView), mark, 0.0, FALSE, 0.0, 1.0);
}

// =====================================================================
//  Refresh callbacks
// =====================================================================

static void refreshStocksTable() {
    std::vector<Stock> snap = A.db->quickSnapshot();

    gtk_list_store_clear(A.stockStore);
    GtkTreeIter iter;
    for (const Stock& s : snap) {
        double change = s.price - s.prevPrice;
        double pct    = (s.prevPrice > 0.0) ? (change / s.prevPrice) * 100.0 : 0.0;

        const char* trend = (change >  0.0001) ? "▲  UP"
                          : (change < -0.0001) ? "▼  DOWN"
                          :                      "—  FLAT";
        const char* fg    = (change >  0.0001) ? "#34d399"
                          : (change < -0.0001) ? "#f87171"
                          :                      "#94a3b8";
        const char* rowBg = (change >  0.0001) ? "#051a0f"
                          : (change < -0.0001) ? "#1a0505"
                          :                      "#0a0e1a";

        char priceBuf[32], changeBuf[32], volBuf[32];
        snprintf(priceBuf,  sizeof(priceBuf),  "Rs.%.2f", s.price);
        snprintf(changeBuf, sizeof(changeBuf), "%+.2f (%+.2f%%)", change, pct);
        snprintf(volBuf,    sizeof(volBuf),    "%ld", s.volume);

        gtk_list_store_append(A.stockStore, &iter);
        gtk_list_store_set(A.stockStore, &iter,
            COL_SYMBOL, s.symbol.c_str(),
            COL_NAME,   s.name.c_str(),
            COL_PRICE,  priceBuf,
            COL_CHANGE, changeBuf,
            COL_VOLUME, volBuf,
            COL_TREND,  trend,
            COL_FG,     fg,
            COL_BG,     rowBg,
            -1);
    }
}

static void refreshStats() {
    int ar = A.db->getActiveReaders();
    int aw = A.db->getActiveWriters();
    int wr = A.db->getWaitingReaders();
    int ww = A.db->getWaitingWriters();

    char buf[64];

    snprintf(buf, sizeof(buf), "%d", ar);
    gtk_label_set_text(GTK_LABEL(A.lblActiveReaders), buf);
    gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(A.pbActiveReaders),
        (double)ar / MAX_READERS);

    snprintf(buf, sizeof(buf), "%d", aw);
    gtk_label_set_text(GTK_LABEL(A.lblActiveWriters), buf);
    gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(A.pbActiveWriters),
        (double)aw / MAX_WRITERS);

    snprintf(buf, sizeof(buf), "%d", wr);
    gtk_label_set_text(GTK_LABEL(A.lblWaitingReaders), buf);
    gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(A.pbWaitingReaders),
        (double)wr / MAX_READERS);

    snprintf(buf, sizeof(buf), "%d", ww);
    gtk_label_set_text(GTK_LABEL(A.lblWaitingWriters), buf);
    gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(A.pbWaitingWriters),
        (double)ww / MAX_WRITERS);

    snprintf(buf, sizeof(buf), "%ld", Logger::instance().totalReads());
    gtk_label_set_text(GTK_LABEL(A.lblTotalReads), buf);

    snprintf(buf, sizeof(buf), "%ld", Logger::instance().totalWrites());
    gtk_label_set_text(GTK_LABEL(A.lblTotalWrites), buf);

    snprintf(buf, sizeof(buf), "%.3fs", Logger::instance().avgReadWait());
    gtk_label_set_text(GTK_LABEL(A.lblAvgReadWait), buf);

    snprintf(buf, sizeof(buf), "%.3fs", Logger::instance().avgWriteWait());
    gtk_label_set_text(GTK_LABEL(A.lblAvgWriteWait), buf);

    // Status bar
    bool running = A.tm->isRunning();
    const char* modeName = "Fair Scheduling";
    switch (A.db->getMode()) {
        case READER_PRIORITY: modeName = "Reader Priority"; break;
        case WRITER_PRIORITY: modeName = "Writer Priority"; break;
        case FAIR_MODE:       modeName = "Fair Scheduling"; break;
    }

    gtk_label_set_text(GTK_LABEL(A.lblStatusState), running ? "Running" : "Idle");

    GtkStyleContext* dotCtx = gtk_widget_get_style_context(A.statusDot);
    if (running) {
        gtk_style_context_add_class(dotCtx, "status-dot-run");
        gtk_style_context_remove_class(dotCtx, "status-dot-stop");
    } else {
        gtk_style_context_add_class(dotCtx, "status-dot-stop");
        gtk_style_context_remove_class(dotCtx, "status-dot-run");
    }

    gtk_label_set_text(GTK_LABEL(A.lblStatusMode), modeName);

    snprintf(buf, sizeof(buf), "Readers: %d/%d  Writers: %d/%d",
        ar + wr, A.tm->isRunning() ? A.tm->readerCount() : 0,
        aw + ww, A.tm->isRunning() ? A.tm->writerCount() : 0);
    gtk_label_set_text(GTK_LABEL(A.lblStatusReaders), buf);
}

static gboolean onRefreshTick(gpointer) {
    auto lines = Logger::instance().drain();
    for (const auto& l : lines) appendLogLine(l);
    refreshStats();
    refreshStocksTable();
    return TRUE;
}

// =====================================================================
//  Button handlers
// =====================================================================

static void onStartClicked(GtkButton*, gpointer) {
    if (A.tm->isRunning()) return;

    int r       = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(A.spinReaders));
    int w       = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(A.spinWriters));
    int modeIdx = gtk_combo_box_get_active(GTK_COMBO_BOX(A.comboMode));
    if (modeIdx < 0) modeIdx = 2;

    A.db->setMode((SyncMode)modeIdx);
    A.tm->start(r, w);

    gtk_widget_set_sensitive(A.btnStart,    FALSE);
    gtk_widget_set_sensitive(A.btnStop,     TRUE);
    gtk_widget_set_sensitive(A.spinReaders, FALSE);
    gtk_widget_set_sensitive(A.spinWriters, FALSE);
    gtk_widget_set_sensitive(A.comboMode,   FALSE);
}

static void onStopClicked(GtkButton*, gpointer) {
    if (!A.tm->isRunning()) return;
    A.tm->stop();

    gtk_widget_set_sensitive(A.btnStart,    TRUE);
    gtk_widget_set_sensitive(A.btnStop,     FALSE);
    gtk_widget_set_sensitive(A.spinReaders, TRUE);
    gtk_widget_set_sensitive(A.spinWriters, TRUE);
    gtk_widget_set_sensitive(A.comboMode,   TRUE);
}

static gboolean onWindowDelete(GtkWidget*, GdkEvent*, gpointer) {
    A.tm->stop();
    Logger::instance().close();
    gtk_main_quit();
    return FALSE;
}

// =====================================================================
//  Widget builders
// =====================================================================

// A single stat card with a large number and optional progress bar.
static GtkWidget* makeStatCard(
        const char* label,
        const char* valClass,
        GtkWidget** valOut,
        const char* pbClass = nullptr,
        GtkWidget** pbOut   = nullptr)
{
    GtkWidget* card = vbox(6);
    addClass(card, "stat-card");
    gtk_widget_set_hexpand(card, TRUE);

    GtkWidget* lbl = gtk_label_new(label);
    gtk_widget_set_halign(lbl, GTK_ALIGN_START);
    addClass(lbl, "stat-card-label");

    GtkWidget* val = gtk_label_new("0");
    gtk_widget_set_halign(val, GTK_ALIGN_START);
    addClass(val, valClass);

    gtk_box_pack_start(GTK_BOX(card), lbl, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(card), val, FALSE, FALSE, 0);

    if (pbClass && pbOut) {
        GtkWidget* pb = gtk_progress_bar_new();
        gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(pb), 0.0);
        addClass(pb, pbClass);
        gtk_box_pack_start(GTK_BOX(card), pb, FALSE, FALSE, 2);
        *pbOut = pb;
    }

    *valOut = val;
    return card;
}

// Controls bar across the top (below header)
static GtkWidget* buildControls() {
    GtkWidget* bar = hbox(24);
    addClass(bar, "controls-bar");
    gtk_widget_set_margin_start(bar, 4);
    gtk_widget_set_margin_end(bar, 4);

    auto makeCtrl = [&](const char* labelText, GtkWidget* ctrl) {
        GtkWidget* col = vbox(3);
        GtkWidget* lbl = gtk_label_new(labelText);
        gtk_widget_set_halign(lbl, GTK_ALIGN_START);
        addClass(lbl, "ctrl-label");
        gtk_box_pack_start(GTK_BOX(col), lbl,  FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(col), ctrl, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(bar), col,  FALSE, FALSE, 0);
    };

    A.spinReaders = gtk_spin_button_new_with_range(1, MAX_READERS, 1);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(A.spinReaders), 6);
    makeCtrl("Investor Threads (Readers)", A.spinReaders);

    A.spinWriters = gtk_spin_button_new_with_range(1, MAX_WRITERS, 1);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(A.spinWriters), 2);
    makeCtrl("Market Feed Threads (Writers)", A.spinWriters);

    A.comboMode = gtk_combo_box_text_new();
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(A.comboMode), "Reader Priority");
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(A.comboMode), "Writer Priority");
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(A.comboMode), "Fair Scheduling");
    gtk_combo_box_set_active(GTK_COMBO_BOX(A.comboMode), 2);
    makeCtrl("Synchronization Mode", A.comboMode);

    // Spacer
    GtkWidget* spacer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_box_pack_start(GTK_BOX(bar), spacer, TRUE, TRUE, 0);

    // Buttons on the right
    GtkWidget* btnBox = hbox(10);
    gtk_widget_set_valign(btnBox, GTK_ALIGN_END);
    gtk_widget_set_margin_bottom(btnBox, 2);

    A.btnStart = gtk_button_new_with_label("▶  Start Simulation");
    addClass(A.btnStart, "btn-start");

    A.btnStop = gtk_button_new_with_label("■  Stop");
    addClass(A.btnStop, "btn-stop");
    gtk_widget_set_sensitive(A.btnStop, FALSE);

    g_signal_connect(A.btnStart, "clicked", G_CALLBACK(onStartClicked), nullptr);
    g_signal_connect(A.btnStop,  "clicked", G_CALLBACK(onStopClicked),  nullptr);

    gtk_box_pack_start(GTK_BOX(btnBox), A.btnStart, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(btnBox), A.btnStop,  FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bar), btnBox, FALSE, FALSE, 0);

    return bar;
}

// Stats panel: 4 big cards (with progress bars) + 4 smaller cards
static GtkWidget* buildStatsPanel() {
    GtkWidget* outer = vbox(10);
    gtk_widget_set_margin_start(outer, 20);
    gtk_widget_set_margin_end(outer, 20);
    gtk_widget_set_margin_top(outer, 14);
    gtk_widget_set_margin_bottom(outer, 6);

    // Section title
    GtkWidget* title = gtk_label_new("THREAD SYNCHRONIZATION");
    gtk_widget_set_halign(title, GTK_ALIGN_START);
    addClass(title, "section-title");
    gtk_box_pack_start(GTK_BOX(outer), title, FALSE, FALSE, 0);

    // Row 1: big cards with progress bars
    GtkWidget* row1 = hbox(10);
    GtkWidget* c1 = makeStatCard("Active Investors",   "stat-val-green", &A.lblActiveReaders, "pb-green", &A.pbActiveReaders);
    GtkWidget* c2 = makeStatCard("Active Market Feeds","stat-val-red",   &A.lblActiveWriters, "pb-red",   &A.pbActiveWriters);
    GtkWidget* c3 = makeStatCard("Waiting Readers",    "stat-val-amber", &A.lblWaitingReaders,"pb-amber", &A.pbWaitingReaders);
    GtkWidget* c4 = makeStatCard("Waiting Writers",    "stat-val-amber", &A.lblWaitingWriters,"pb-amber", &A.pbWaitingWriters);

    gtk_box_pack_start(GTK_BOX(row1), c1, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(row1), c2, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(row1), c3, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(row1), c4, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(outer), row1, FALSE, FALSE, 0);

    // Row 2: smaller metric cards
    GtkWidget* row2 = hbox(10);
    GtkWidget* d1 = makeStatCard("Total Reads",       "stat-val-small", &A.lblTotalReads);
    GtkWidget* d2 = makeStatCard("Total Writes",      "stat-val-small", &A.lblTotalWrites);
    GtkWidget* d3 = makeStatCard("Avg Reader Wait",   "stat-val-small", &A.lblAvgReadWait);
    GtkWidget* d4 = makeStatCard("Avg Writer Wait",   "stat-val-small", &A.lblAvgWriteWait);

    // Override padding for smaller cards
    GtkWidget* smallCards[] = {d1, d2, d3, d4};
    for (int i = 0; i < 4; ++i) {
        gtk_widget_set_margin_top(smallCards[i], 0);
        gtk_widget_set_margin_bottom(smallCards[i], 0);
    }

    gtk_box_pack_start(GTK_BOX(row2), d1, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(row2), d2, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(row2), d3, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(row2), d4, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(outer), row2, FALSE, FALSE, 0);

    return outer;
}

// Stock data table
static GtkWidget* buildStocksPane() {
    GtkWidget* outer = vbox(8);
    gtk_widget_set_margin_start(outer, 20);
    gtk_widget_set_margin_end(outer, 20);
    gtk_widget_set_margin_top(outer, 8);
    gtk_widget_set_margin_bottom(outer, 8);

    GtkWidget* title = gtk_label_new("LIVE MARKET DATA");
    gtk_widget_set_halign(title, GTK_ALIGN_START);
    addClass(title, "section-title");
    gtk_box_pack_start(GTK_BOX(outer), title, FALSE, FALSE, 0);

    A.stockStore = gtk_list_store_new(NUM_COLS,
        G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING,
        G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING,
        G_TYPE_STRING, G_TYPE_STRING);

    GtkWidget* view = gtk_tree_view_new_with_model(GTK_TREE_MODEL(A.stockStore));
    gtk_tree_view_set_grid_lines(GTK_TREE_VIEW(view), GTK_TREE_VIEW_GRID_LINES_NONE);
    gtk_tree_view_set_rules_hint(GTK_TREE_VIEW(view), FALSE);
    gtk_tree_view_set_activate_on_single_click(GTK_TREE_VIEW(view), FALSE);

    auto addCol = [&](const char* title, int col, bool colored, int minW) {
        GtkCellRenderer* r = gtk_cell_renderer_text_new();
        g_object_set(r, "ypad", 8, "xpad", 12, nullptr);
        GtkTreeViewColumn* c = gtk_tree_view_column_new_with_attributes(
            title, r, "text", col, nullptr);
        if (colored) {
            gtk_tree_view_column_add_attribute(c, r, "foreground", COL_FG);
        }
        gtk_tree_view_column_add_attribute(c, r, "cell-background", COL_BG);
        gtk_tree_view_column_set_resizable(c, TRUE);
        gtk_tree_view_column_set_min_width(c, minW);
        gtk_tree_view_append_column(GTK_TREE_VIEW(view), c);
    };

    addCol("SYMBOL",  COL_SYMBOL, FALSE, 80);
    addCol("COMPANY", COL_NAME,   FALSE, 200);
    addCol("PRICE",   COL_PRICE,  TRUE,  100);
    addCol("CHANGE",  COL_CHANGE, TRUE,  160);
    addCol("VOLUME",  COL_VOLUME, FALSE, 110);
    addCol("TREND",   COL_TREND,  TRUE,  90);

    GtkWidget* scroll = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
                                   GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(scroll), view);
    gtk_widget_set_vexpand(scroll, TRUE);

    gtk_box_pack_start(GTK_BOX(outer), scroll, TRUE, TRUE, 0);
    return outer;
}

// Execution log panel
static GtkWidget* buildLogPane() {
    GtkWidget* outer = vbox(8);
    gtk_widget_set_margin_start(outer, 20);
    gtk_widget_set_margin_end(outer, 20);
    gtk_widget_set_margin_top(outer, 8);
    gtk_widget_set_margin_bottom(outer, 12);

    GtkWidget* header = hbox(10);
    GtkWidget* title = gtk_label_new("EXECUTION LOG");
    gtk_widget_set_halign(title, GTK_ALIGN_START);
    addClass(title, "section-title");

    GtkWidget* legend = hbox(16);
    auto makeDot = [&](const char* color, const char* label) {
        GtkWidget* row = hbox(4);
        GtkWidget* dot = gtk_label_new("●");
        GtkWidget* lbl = gtk_label_new(label);
        // Inline color via markup
        char markup[64];
        snprintf(markup, sizeof(markup), "<span color='%s'>●</span>", color);
        gtk_label_set_markup(GTK_LABEL(dot), markup);
        addClass(lbl, "stat-card-label");
        gtk_box_pack_start(GTK_BOX(row), dot, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(row), lbl, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(legend), row, FALSE, FALSE, 0);
    };
    makeDot("#60a5fa", "Investor");
    makeDot("#fbbf24", "Market Feed");
    makeDot("#a78bfa", "System");

    gtk_box_pack_start(GTK_BOX(header), title,  FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(header),   legend, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(outer), header, FALSE, FALSE, 0);

    A.logBuffer = gtk_text_buffer_new(nullptr);
    A.logView   = gtk_text_view_new_with_buffer(A.logBuffer);
    gtk_text_view_set_editable(GTK_TEXT_VIEW(A.logView), FALSE);
    gtk_text_view_set_monospace(GTK_TEXT_VIEW(A.logView), TRUE);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(A.logView), FALSE);

    // Text tags for log coloring
    A.tagReader  = gtk_text_buffer_create_tag(A.logBuffer, "reader",
        "foreground", "#60a5fa", nullptr);
    A.tagWriter  = gtk_text_buffer_create_tag(A.logBuffer, "writer",
        "foreground", "#fbbf24", nullptr);
    A.tagSystem  = gtk_text_buffer_create_tag(A.logBuffer, "system",
        "foreground", "#a78bfa", nullptr);
    A.tagDefault = gtk_text_buffer_create_tag(A.logBuffer, "default",
        "foreground", "#64748b", nullptr);

    GtkWidget* scroll = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
                                   GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(scroll), A.logView);
    gtk_widget_set_vexpand(scroll, TRUE);

    gtk_box_pack_start(GTK_BOX(outer), scroll, TRUE, TRUE, 0);
    return outer;
}

// Bottom status bar
static GtkWidget* buildStatusBar() {
    GtkWidget* bar = hbox(12);
    addClass(bar, "status-bar");

    A.statusDot = gtk_label_new("●");
    addClass(A.statusDot, "status-dot-stop");

    A.lblStatusState = gtk_label_new("Idle");
    addClass(A.lblStatusState, "status-text");

    GtkWidget* sep1 = gtk_label_new("·");
    addClass(sep1, "status-text");

    GtkWidget* modeLbl = gtk_label_new("Mode:");
    addClass(modeLbl, "status-text");

    A.lblStatusMode = gtk_label_new("Fair Scheduling");
    addClass(A.lblStatusMode, "status-badge");

    GtkWidget* spacer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);

    A.lblStatusReaders = gtk_label_new("");
    addClass(A.lblStatusReaders, "status-text");

    GtkWidget* credit = gtk_label_new(
        "CS-2006 Operating Systems  •  Mohsin Hassan & Ali Khurram");
    addClass(credit, "status-text");
    gtk_widget_set_opacity(credit, 0.5);

    gtk_box_pack_start(GTK_BOX(bar), A.statusDot,       FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bar), A.lblStatusState,  FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bar), sep1,               FALSE, FALSE, 4);
    gtk_box_pack_start(GTK_BOX(bar), modeLbl,            FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bar), A.lblStatusMode,    FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bar), spacer,             TRUE,  TRUE,  0);
    gtk_box_pack_start(GTK_BOX(bar), A.lblStatusReaders, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bar), gtk_label_new("·"), FALSE, FALSE, 4);
    gtk_box_pack_start(GTK_BOX(bar), credit,             FALSE, FALSE, 0);

    return bar;
}

// =====================================================================
//  main
// =====================================================================

int main(int argc, char** argv) {
    srand((unsigned)time(nullptr));
    gtk_init(&argc, &argv);

    Logger::instance().init("logs/simulation.log");
    Logger::instance().log("Application started.");

    A.db = new StockDatabase();
    A.db->initialize();
    A.tm = new ThreadManager(A.db);

    applyCss();

    // ── Window with header bar ──────────────────────────────────────
    A.window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_default_size(GTK_WINDOW(A.window), 1280, 900);
    g_signal_connect(A.window, "delete-event", G_CALLBACK(onWindowDelete), nullptr);

    GtkWidget* headerBar = gtk_header_bar_new();
    gtk_header_bar_set_show_close_button(GTK_HEADER_BAR(headerBar), TRUE);
    gtk_header_bar_set_title(GTK_HEADER_BAR(headerBar),
        "Stock Market Monitor");
    gtk_header_bar_set_subtitle(GTK_HEADER_BAR(headerBar),
        "Reader–Writer Synchronization  ·  POSIX Threads");
    gtk_window_set_titlebar(GTK_WINDOW(A.window), headerBar);

    // ── Main layout ─────────────────────────────────────────────────
    GtkWidget* root = vbox(0);

    // Controls
    gtk_box_pack_start(GTK_BOX(root), buildControls(), FALSE, FALSE, 0);

    // Thin separator
    GtkWidget* sep = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_box_pack_start(GTK_BOX(root), sep, FALSE, FALSE, 0);

    // Stats panel
    gtk_box_pack_start(GTK_BOX(root), buildStatsPanel(), FALSE, FALSE, 0);

    // Separator before content
    GtkWidget* sep2 = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_widget_set_margin_start(sep2, 20);
    gtk_widget_set_margin_end(sep2, 20);
    gtk_box_pack_start(GTK_BOX(root), sep2, FALSE, FALSE, 4);

    // Resizable pane: stocks on top, log on bottom
    GtkWidget* paned = gtk_paned_new(GTK_ORIENTATION_VERTICAL);
    gtk_paned_set_position(GTK_PANED(paned), 340);
    gtk_widget_set_vexpand(paned, TRUE);

    gtk_paned_add1(GTK_PANED(paned), buildStocksPane());
    gtk_paned_add2(GTK_PANED(paned), buildLogPane());

    gtk_box_pack_start(GTK_BOX(root), paned, TRUE, TRUE, 0);

    // Status bar
    GtkWidget* sepStatus = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_box_pack_start(GTK_BOX(root), sepStatus, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(root), buildStatusBar(), FALSE, FALSE, 0);

    gtk_container_add(GTK_CONTAINER(A.window), root);
    gtk_widget_show_all(A.window);

    // Initial render
    refreshStocksTable();
    refreshStats();

    // Refresh every 250 ms
    A.refreshTimerId = g_timeout_add(250, onRefreshTick, nullptr);

    gtk_main();

    g_source_remove(A.refreshTimerId);
    delete A.tm;
    delete A.db;
    return 0;
}
