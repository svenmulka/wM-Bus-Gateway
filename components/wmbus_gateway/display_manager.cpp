#include "display_manager.h"

namespace esphome
{
    namespace wmbus_gateway
    {

        const static char* TAG = "DisplayManager";
        const static char* DISPLAY_TIMEOUT_TAG = "display_off";

        DisplayManager::DisplayManager(
            ssd1306_base::SSD1306*          display,
            binary_sensor::BinarySensor*    button)
        : display(display)
        , button(button)
        {
        }

        uint32_t DisplayManager::get_update_interval() const
        {
            if (this->current_screen)
                return this->current_screen->get_update_interval();
            return 0;
        }

        float DisplayManager::get_setup_priority() const
        {
            if (this->display)
                return this->display->get_actual_setup_priority() - 1;
            return 0;
        }

        void DisplayManager::draw_next()
        {
            if (!this->display)
                return;
            if (!this->current_screen)
                return;

            if (this->display->is_on())
                this->change_page();
            else
                this->display->turn_on();

            this->current_screen->reinit();
            this->update();
            this->start_poller();
            this->set_timeout(
                DISPLAY_TIMEOUT_TAG,
                this->display_timeout,
                [this]()
                {
                    this->display->turn_off();
                    this->stop_poller(); 
                }
            );
        }

        void DisplayManager::call_setup()
        {
            button->add_on_state_callback([this](bool state)
            { 
                if (!state) return;
                this->draw_next();
            });

            this->add_screen(new ConnectionInfoScreen());
            this->add_screen(new RuntimeInfoScreen());
            this->add_screen(new QRCodeScreen());

            if (!this->display || this->display->is_failed())
            {
                ESP_LOGE(TAG, "Display initialization failed");
                this->mark_failed();
                return;
            }

            auto ss = SplashScreen();
            ss.render(*this->display);
            this->display->display();

            this->set_timeout(DISPLAY_TIMEOUT_TAG, 10'000, [this]()
            { 
                this->draw_next(); 
            });
        }

        void DisplayManager::update()
        {
            if (!this->current_screen)
                return;
            if (!this->display)
                return;

            auto current_interval = this->get_update_interval();

            this->current_screen->render(*this->display);
            this->display->display();

            auto new_interval = this->get_update_interval();
            if (current_interval != new_interval)
                this->start_poller();
        }

#ifdef USE_WMBUS_METER_SENSOR
        void DisplayManager::add_sensor(wmbus_meter::Sensor *sensor)
        {
            auto screen = new SensorScreen(sensor);
            this->add_screen(screen);

            sensor->add_on_state_callback([this, screen](float state)
            {
                if (this->current_screen == screen)
                    this->update();
            });
        }
#endif

        // Add screen at the end of Singly linked circular list
        void DisplayManager::add_screen(Screen* screen)
        {
            // Check for empty list
            if (!this->current_screen)
            {
                // link to first element in list
                screen->next = screen;
                this->current_screen = screen;
                this->last_screen    = screen;
            }
            else
            {
                // link between last and first element in list
                screen->next = this->last_screen->next;
                this->last_screen->next = screen;
                this->last_screen = screen;
            }
        }

        // Next in Singly linked circular list
        void DisplayManager::change_page()
        {
            if (this->current_screen && this->current_screen->next)
                this->current_screen = this->current_screen->next;
        }

        void DisplayManager::set_display_timeout(uint32_t timeout)
        {
            this->display_timeout = timeout;
        }
    }
}
