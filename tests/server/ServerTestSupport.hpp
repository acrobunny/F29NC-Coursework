/***************************************************************************
*
* File: ServerTestSupport.hpp
* Author: Ewan Begg
* Description: Helpers shared by the Server tests: a scripted test client
*              and a collector for session reports.
*
***************************************************************************/

#ifndef FTP_SERVER_TEST_SUPPORT_HPP
#define FTP_SERVER_TEST_SUPPORT_HPP

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <vector>

#include <boost/asio/buffer.hpp>
#include <boost/asio/connect.hpp>
#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/asio/read.hpp>
#include <boost/asio/write.hpp>

#include "ControlChannel.hpp"
#include "ServerSettings.hpp"

namespace ServerTestSupport
{
    using boost::asio::ip::tcp;
    using namespace FTP;

    /** @brief Stop the test with an exception if a step that must work failed. */
    inline void mustSucceed(const Core::Result<void>& result)
    {
        if (!result.ok())
        {
            throw std::runtime_error(result.error().message);
        }
    }

    /**
    * @brief A plain FTP client, scripted one command at a time, for driving the server.
    */
    class TestClient
    {
    private:
        std::unique_ptr<boost::asio::io_context> ownContext;
        boost::asio::io_context& ioContext;
        Core::ControlChannel channel;

        static tcp::socket connectTo(boost::asio::io_context& context, std::uint16_t port)
        {
            tcp::socket socket(context);
            socket.connect(tcp::endpoint(boost::asio::ip::make_address("127.0.0.1"), port));
            return socket;
        }

        /* The port from "227 Entering Passive Mode (h1,h2,h3,h4,p1,p2)" */
        static std::uint16_t passivePort(const Core::Reply& reply)
        {
            const std::string& text = reply.lines.front();
            const std::string numbers = text.substr(text.find('(') + 1, text.find(')') - text.find('(') - 1);
            const std::size_t lastComma = numbers.rfind(',');
            const std::size_t secondLastComma = numbers.rfind(',', lastComma - 1);
            const auto high = std::stoul(numbers.substr(secondLastComma + 1, lastComma - secondLastComma - 1));
            const auto low = std::stoul(numbers.substr(lastComma + 1));
            return static_cast<std::uint16_t>(high * 256 + low);
        }

        tcp::socket openData(const Core::Reply& passiveReply)
        {
            return connectTo(ioContext, passivePort(passiveReply));
        }

    public:
        /** @brief Connect to a server listening on 127.0.0.1. */
        explicit TestClient(std::uint16_t port)
            : ownContext(std::make_unique<boost::asio::io_context>()),
              ioContext(*ownContext),
              channel(connectTo(*ownContext, port), Core::Timeouts{})
        {
        }

        /** @brief Use one end of an already connected socket pair. */
        explicit TestClient(tcp::socket connectedSocket)
            : ioContext(static_cast<boost::asio::io_context&>(connectedSocket.get_executor().context())),
              channel(std::move(connectedSocket), Core::Timeouts{})
        {
        }

        /** @brief Read one reply; a failed read fails the test. */
        Core::Reply readReply()
        {
            return channel.readReply().value();
        }

        /** @brief Send a command and read its reply. */
        Core::Reply command(const std::string& action, const std::string& argument = "")
        {
            mustSucceed(channel.sendCommand(Core::Command{action, argument}));
            return readReply();
        }

        /** @brief Send a raw line, e.g. one that is not a valid command. */
        Core::Reply rawLine(const std::string& line)
        {
            mustSucceed(channel.sendCommand(Core::Command{line, ""}));
            return readReply();
        }

        /** @brief PASV then STOR, sending @p contents. Returns the reply codes in order. */
        std::vector<std::uint16_t> store(const std::string& fileName, const std::string& contents)
        {
            const Core::Reply passive = command("PASV");
            std::vector<std::uint16_t> codes{passive.code};

            mustSucceed(channel.sendCommand(Core::Command{"STOR", fileName}));
            tcp::socket data = openData(passive);
            boost::asio::write(data, boost::asio::buffer(contents));
            data.close();

            codes.push_back(readReply().code);
            codes.push_back(readReply().code);
            return codes;
        }

        /** @brief PASV then RETR, collecting the file in @p received. Returns the reply codes in order. */
        std::vector<std::uint16_t> retrieve(const std::string& fileName, std::string& received)
        {
            const Core::Reply passive = command("PASV");
            std::vector<std::uint16_t> codes{passive.code};

            mustSucceed(channel.sendCommand(Core::Command{"RETR", fileName}));
            tcp::socket data = openData(passive);
            boost::system::error_code endOfFile;
            received.clear();
            boost::asio::read(data, boost::asio::dynamic_buffer(received), endOfFile);

            codes.push_back(readReply().code);
            codes.push_back(readReply().code);
            return codes;
        }

        /** @brief Drop the connection without QUIT. */
        void close()
        {
            channel.close();
        }
    };

    /**
    * @brief Whether an FTP server answers on a port: it accepts a connection
    *        and sends its 220 greeting.
    *
    * Checking for the greeting, not just the connection, matters on systems
    * such as WSL where something else can accept a connection to a port the
    * server has already closed.
    */
    inline bool serverAnswersOn(std::uint16_t port)
    {
        boost::asio::io_context context;
        tcp::socket socket(context);
        boost::system::error_code errorCode;
        bool answered = false;

        socket.connect(tcp::endpoint(boost::asio::ip::make_address("127.0.0.1"), port), errorCode);
        if (!errorCode)
        {
            Core::Timeouts shortTimeouts;
            shortTimeouts.reply = std::chrono::milliseconds(500);
            Core::ControlChannel channel(std::move(socket), shortTimeouts);
            const Core::Result<Core::Reply> greeting = channel.readReply();
            answered = greeting.ok() && greeting.value().code == Core::ReplyCode::Ready;
        }

        return answered;
    }

    /**
    * @brief Collects the reports the server passes to its callback.
    */
    class ReportCollector
    {
    private:
        std::mutex lock;
        std::condition_variable reportArrived;
        std::vector<Server::SessionReport> collected;

    public:
        /** @brief The callback to give the server. */
        Server::SessionCompleteCallback callback()
        {
            return [this](const Server::SessionReport& report)
            {
                const std::lock_guard<std::mutex> guard(lock);
                collected.push_back(report);
                reportArrived.notify_all();
            };
        }

        /** @brief Wait until at least @p count reports have arrived. */
        bool waitFor(std::size_t count)
        {
            std::unique_lock<std::mutex> guard(lock);
            return reportArrived.wait_for(guard, std::chrono::seconds(5), [this, count]()
            {
                return collected.size() >= count;
            });
        }

        /** @brief The reports so far. */
        std::vector<Server::SessionReport> reports()
        {
            const std::lock_guard<std::mutex> guard(lock);
            return collected;
        }
    };
} // namespace ServerTestSupport

#endif // FTP_SERVER_TEST_SUPPORT_HPP