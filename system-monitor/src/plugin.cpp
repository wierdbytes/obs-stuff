#include "views.hpp"

#include <obs-frontend-api.h>
#include <obs-module.h>
#include <util/config-file.h>

#include <QAction>
#include <QBoxLayout>
#include <QFrame>
#include <QMainWindow>
#include <QMenu>
#include <QStatusBar>

OBS_DECLARE_MODULE()

MODULE_EXPORT const char *obs_module_name(void)
{
	return "System Monitor";
}

MODULE_EXPORT const char *obs_module_description(void)
{
	return "CPU and GPU load, temperature and history in a dock and in the status bar";
}

// A checkable item in `menu` that shows and hides `widget`. The choice is kept
// in OBS's user.ini under `key`.
static void addToggle(QMenu *menu, const QString &text, const char *key, QWidget *widget)
{
	constexpr const char *section = "SystemMonitor";
	config_t *config = obs_frontend_get_user_config();
	config_set_default_bool(config, section, key, true);

	QAction *action = menu->addAction(text);
	action->setCheckable(true);
	action->setChecked(config_get_bool(config, section, key));
	widget->setVisible(action->isChecked());

	QObject::connect(action, &QAction::toggled, widget, [widget, key](bool visible) {
		widget->setVisible(visible);
		config_t *config = obs_frontend_get_user_config();
		config_set_bool(config, section, key, visible);
		config_save_safe(config, "tmp", nullptr);
	});
}

static void addToStatusBar(const std::shared_ptr<Monitor> &monitor)
{
	auto *window = static_cast<QMainWindow *>(obs_frontend_get_main_window());
	QStatusBar *bar = window->statusBar();

	// OBS has no API for its status bar. Its indicators are frames in one row
	// (StatusBarWidget.ui), which the theme styles: join them, before OBS's own
	// CPU usage. If a later OBS has no such row, go to the end of the bar.
	auto *next = bar->findChild<QFrame *>("cpuFrame");
	auto *row = next ? qobject_cast<QBoxLayout *>(next->parentWidget()->layout()) : nullptr;

	// Plugins cannot add to OBS's settings window; the Tools menu is their place.
	auto *menu = new QMenu(window);
	static_cast<QAction *>(obs_frontend_add_tools_menu_qaction("CPU / GPU in Status Bar"))->setMenu(menu);

	const auto add = [&](const QString &name, const char *key, const QString &toolTip, const Meter &meter) {
		auto *frame = new QFrame;
		frame->setToolTip(toolTip);
		auto *layout = new QHBoxLayout(frame);
		layout->setContentsMargins(0, 0, 0, 0);
		layout->addWidget(new StatusView(monitor, name, meter));
		if (row)
			row->insertWidget(row->indexOf(next), frame);
		else
			bar->addPermanentWidget(frame);
		addToggle(menu, "Show " + name, key, frame);
	};
	add("CPU", "StatusBarCPU", "CPU load and temperature of the whole system", monitor->cpu);
	add("GPU", "StatusBarGPU", "GPU load and temperature of the whole system", monitor->gpu);
}

bool obs_module_load(void)
{
	auto monitor = std::make_shared<Monitor>();

	// OBS puts the widget in a dock and owns it from here on.
	auto *dock = new DockView(monitor);
	if (!obs_frontend_add_dock_by_id("system-monitor", "CPU / GPU", dock)) {
		delete dock;
		return false;
	}
	addToStatusBar(monitor);
	return true;
}
