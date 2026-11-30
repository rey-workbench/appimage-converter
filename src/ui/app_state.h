#ifndef APP_STATE_H
#define APP_STATE_H

#include <adwaita.h>

typedef struct {
    AdwApplicationWindow *win;
    AdwViewStack *stack;
    GtkButton *drop_btn;
    GtkImage *drop_icon;
    GtkLabel *file_label;
    GtkLabel *file_sub;
    AdwEntryRow *pkg_row;
    AdwEntryRow *ver_row;
    AdwEntryRow *desc_row;
    AdwEntryRow *cat_row;
    AdwActionRow *outdir_row;
    AdwSwitchRow *install_switch;
    GtkProgressBar *progress;
    GtkLabel *status_label;
    GtkExpander *log_expander;
    GtkTextView *log_view;
    GtkButton *convert_btn;
    GtkListBox *installed_list;
    GtkWidget *installed_empty;
    char *selected_file;
    GPtrArray *batch_files;
    char *selected_outdir;
    gint ref_count;
    gboolean destroyed;
    guint pulse_timer_id;
    guint inspect_gen;
} AppState;

#endif
