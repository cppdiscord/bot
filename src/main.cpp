#include <filesystem>
#include <iostream>
#include <format>
#include <string>
#include <vector>
#include <fstream>
#include <dpp/dpp.h>
#include <stdexcept>
#include <algorithm>
#include "commands/commands.h"
#include "globals/globals.h"
#include "utils/suggestion/suggestion.h"
#include "utils/moderation/moderation.h"
#include <execution>
#include <yaml-cpp/yaml.h>

using json = nlohmann::json;

std::vector<cmdStruct> cmdList = {
    { "topic", "Get a topic question", cmd::topicCommand },
    { "beginner", "Get a beginner's guide to C++", cmd::beginnerCommand },
    { "coding", "Get a coding question", cmd::codingCommand },
    { "close", "Close a ticket or forum post", cmd::closeCommand },
    { "ticket", "Open a ticket", cmd::ticketCommand, { dpp::command_option(dpp::command_option_type::co_user, "participant", "Add participant", false) }},
    { "code", "Formatting code on Discord", cmd::codeCommand },
    { "project", "Get a project idea", cmd::projectCommand },
    { "rule", "Get the server rules", cmd::ruleCommand, { dpp::command_option(dpp::command_option_type::co_integer, "number", "Rule to mention", false) }}
};

int main()
{
    YAML::Node config = YAML::LoadFile("config.yaml");
    std::string globalsConfigError;
    
    [[unlikely]] if (!globals::loadFromConfig(config, globalsConfigError))
    {
	std::cerr << std::format("[!] Invalid configuration: {}\n", globalsConfigError);
        return 1;
    }

    dpp::cluster bot(config["token"].as<std::string>(), dpp::i_default_intents | dpp::i_message_content);
    ModerationService moderationService(bot);

    bot.on_ready([&bot](const dpp::ready_t& event) {
        std::cout << "[!] Bot ready\n";
        bot.set_presence(dpp::presence(dpp::presence_status::ps_online, dpp::activity_type::at_watching, "cppdiscord.com"));

        [[likely]] if (dpp::run_once<struct bulkRegister>())
        {
            std::vector<dpp::slashcommand> slashcommands;

	    std::for_each(std::execution::par_unseq, cmdList.begin(), cmdList.end(), [&](auto& item)
     	    {
                dpp::slashcommand slashCommand;
                slashCommand.set_name(item.name);
                slashCommand.set_description(item.desc);
                slashCommand.set_application_id(bot.me.id);

                for (const dpp::command_option& arg : item.args)
                    slashCommand.add_option(arg);

                if (item.permissions)
                    slashCommand.set_default_permissions(dpp::permission(item.permissions));
	
                slashcommands.push_back(slashCommand);
            });

            bot.global_bulk_command_create(slashcommands);
        }
    });

    bot.on_slashcommand([&bot](const dpp::slashcommand_t& event) {
 	std::for_each(std::execution::par_unseq, cmdList.begin(), cmdList.end(), [&](const auto& item)
        {
            [[likely]] if (item.name == event.command.get_command_name())
            {
                item.function(bot, event);
                return;
            }
        });
    });

    bot.on_message_create([&bot, &moderationService](const dpp::message_create_t& event) {
        if (moderationService.handleMessage(event))
            return;

        const dpp::channel* channel = dpp::find_channel(event.msg.channel_id);

        [[likely]] if (channel && channel->name == "suggestions")
            utils::suggestion::createSuggestion(bot, event);
    });

    bot.on_button_click([&bot](const dpp::button_click_t& event) {
        if (event.custom_id == "delSuggestion")
            utils::suggestion::deleteSuggestion(bot, event);
        else if (event.custom_id == "editSuggestion")
            utils::suggestion::editSuggestion(bot, event);
        else if (event.custom_id.starts_with("hint_button_"))
            cmd::handleProjectHintButton(bot, event);
    });

    bot.on_form_submit([&bot](const dpp::form_submit_t& event) {
        [[likely]] if (event.custom_id == "editModal")
            utils::suggestion::showSuggestionEditModal(bot, event);
    });

    bot.start(dpp::st_wait);
    return 0;
}
