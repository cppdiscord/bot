#include "globals.h"
#include <format>
#include "snowflake.h"
#include <array>
#include <cstdint>
#include <string>
#include <yaml-cpp/node/node.h>
#include <yaml-cpp/node/type.h>
#include <yaml-cpp/yaml.h>

namespace
{
    bool parseSnowflake(const YAML::Node config, const char* key, dpp::snowflake& out)
    {

	[[unlikely]] if (!config[key].IsDefined())
            return false;

        
	const auto& value = config[key];
	switch (value.Type())
	{	
		
		[[likely]] case YAML::NodeType::Scalar:
		     out = value.Tag() == "?" ? dpp::snowflake(value.as<std::uint64_t>()) 
		       		     	      : dpp::snowflake(value.as<std::string>());
		     return true;
		[[unlikely]] default:
		    return false;

	}

    }
}

namespace globals
{
    namespace emoji
    {
        dpp::snowflake yes{};
        dpp::snowflake no{};
    }

    namespace channel
    {
        dpp::snowflake rulesId{};
        dpp::snowflake jailId{};
    }

    namespace category
    {
        dpp::snowflake ticketId{};
    }

    namespace role
    {
        dpp::snowflake staffId{};
        dpp::snowflake jailId{};
    }

    bool loadFromConfig(const YAML::Node& config, std::string& error)
    {
	static std::array<std::pair<const char*, dpp::snowflake>, 5> snowflakes = {{{"emoji_yes_id", emoji::yes}, {"emoji_no_id", emoji::no}, 
										   {"channel_rules_id", channel::rulesId}, 
										   {"channel_jail_id", channel::jailId}, 
										   {"category_ticket_id", channel::jailId}}};
		
	for (auto& [str, snowflake] : snowflakes){
		[[unlikely]] if (!parseSnowflake(config, str, snowflake))
		{
		    error = std::format("Missing or invalid config key: {}", str);
		    return false;		    
		}
	}
        
	return true;
    }
}
