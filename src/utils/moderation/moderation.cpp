#include "moderation.h"
#include "../../globals/globals.h"
#include <algorithm>
#include <execution>
#include "blocked_extension.h"

ModerationService::ModerationService(dpp::cluster& bot) : bot(bot) {}

void ModerationService::cleanupOldEntries(const std::chrono::steady_clock::time_point& now)
{
    const auto threshold = now - cleanupThreshold;	
       
    std::erase_if(state, 
	[&](const auto& entry)
    	{
        	return entry.second.lastPostTime < threshold;
    	}
    );

}

std::string ModerationService::makeMessageSignature(const dpp::message& msg)
{
    std::string signature = msg.content;

    std::for_each(std::execution::par_unseq, msg.attachments.begin(), msg.attachments.end(), 
       [&signature](const auto& att)
       {
        	signature += '|';
        	signature += att.filename;
        	signature += '|';
  	        signature += std::to_string(att.size);
       }
    );
    
    std::for_each(std::execution::par_unseq, msg.embeds.begin(), msg.embeds.end(),
  	[&signature](const auto& emb)
	{
		signature += '|';
		signature += emb.title;
		signature += '|';
		signature += emb.description;
		signature += '|';
		signature += emb.url;
    	}
    );

    return signature;
}

bool ModerationService::hasBlockedAttachment(const dpp::message& msg)
{
    return std::any_of(
        std::execution::par_unseq, msg.attachments.begin(), msg.attachments.end(),
        [](const dpp::attachment& att) { return moderation::hasBlockedExtension(att.filename); });
}

bool ModerationService::handleMessage(const dpp::message_create_t& event)
{

    [[unlikely]] if (event.msg.author.is_bot() || (event.msg.content.empty() &&
        		 	      event.msg.attachments.empty() &&
        			      event.msg.embeds.empty()))
        return false;

    if (hasBlockedAttachment(event.msg))
    {
        bot.message_delete(event.msg.id, event.msg.channel_id);

        dpp::message blockMessage(
            event.msg.channel_id,
            dpp::utility::user_mention(event.msg.author.id) + " " + std::string(executableBlockMsg));
        blockMessage.set_allowed_mentions(false, false, false, false, {event.msg.author.id}, {});
        bot.message_create(blockMessage);

        return true;
    }

    const auto now = std::chrono::steady_clock::now();
    const auto userId = event.msg.author.id;
    const std::string signature = makeMessageSignature(event.msg);

    bool warn = false;
    bool jail = false;
    std::vector<PostedMessage> toDelete;
    dpp::snowflake targetChannel{};

    {
        std::scoped_lock lock(mtx);
        cleanupOldEntries(now);

        auto& userState = state[userId];
        const bool sameMessage = (signature == userState.lastSignature);
        const bool withinWindow = (now - userState.lastPostTime) <= crossPostWindow;
        userState.lastPostTime = now;

        if (!sameMessage || !withinWindow)
        {
            userState.lastSignature = signature;
            userState.messages.clear();
        }

        const dpp::snowflake currentChannel = event.msg.channel_id;
        const bool channelAlreadySeen = std::any_of(
            userState.messages.begin(), userState.messages.end(),
            [&](const PostedMessage& m) { return m.channelId == currentChannel; });

        if (!channelAlreadySeen)
            userState.messages.push_back({currentChannel, event.msg.id});

        const std::size_t count = userState.messages.size();
	
        if (count == 2)
        {
            warn = true;
            targetChannel = event.msg.channel_id;
        }
        else if (count >= 3)
        {
            jail = true;
            toDelete = std::move(userState.messages);
            state.erase(userId);
        }
    }

    if (warn)
    {
        bot.message_delete(event.msg.id, targetChannel);

        dpp::message warnMessage(targetChannel,
            dpp::utility::user_mention(userId) + " " + std::string(warningMsg));
        warnMessage.set_allowed_mentions(false, false, false, false, {userId}, {});
        bot.message_create(warnMessage);

        return true;
    }

    if (jail)
    {
	std::for_each(std::execution::par_unseq, toDelete.begin(), toDelete.end(), 
	    [&](const auto& m)
	    {
            	bot.message_delete(m.messageId, m.channelId);
            }
	);

        bot.guild_member_add_role(
            event.msg.guild_id,
            userId,
            globals::role::jailId
        );

        dpp::message jailMessage(globals::channel::jailId,
            dpp::utility::user_mention(userId) + " " + std::string(jailMsg));
        jailMessage.set_allowed_mentions(false, false, false, false, {userId}, {});
        bot.message_create(jailMessage);

        return true;
    }

    return false;
}
