/***************************************************************************
*
* File: Test_ControlChannel.cpp
* Author: Ewan Begg
* Description: Tests for ControlChannel. The test plays the other end of
*              the connection, so it controls exactly what bytes arrive.
*
***************************************************************************/

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>

#include <boost/asio/buffer.hpp>
#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/asio/write.hpp>

#include "ControlChannel.hpp"

using namespace FTP_Core;
using boost::asio::ip::tcp;

namespace
{
    /* Connect a socket to a ControlChannel over loopback (127.0.0.1) */
    struct Connection
    {
        boost::asio::io_context ioContext;
        tcp::acceptor acceptor{ioContext, tcp::endpoint(boost::asio::ip::make_address("127.0.0.1"), 0)};
        tcp::socket peer{ioContext};
        std::unique_ptr<ControlChannel> channel;

        Connection()
        {
            peer.connect(acceptor.local_endpoint());
            channel = std::make_unique<ControlChannel>(acceptor.accept());
        }

        void peerSends(const std::string& bytes)
        {
            boost::asio::write(peer, boost::asio::buffer(bytes));
        }
    };
} // namespace

SCENARIO("Reading lines from the control connection", "[control_channel]")
{
    GIVEN("a connected control channel")
    {
        Connection connection;

        WHEN("a line arrives in two pieces")
        {
            connection.peerSends("220 Re");
            connection.peerSends("ady\r\n");

            THEN("it is read as one line without CRLF")
            {
                CHECK(connection.channel->readLine().value() == "220 Ready");
            }
        }

        WHEN("the peer disconnects part-way through a line")
        {
            connection.peerSends("220 Re");
            connection.peer.close();

            THEN("ConnectionClosed is reported")
            {
                CHECK(connection.channel->readLine().error().code == ErrorCode::ConnectionClosed);
            }
        }

        WHEN("a line is longer than the limit")
        {
            connection.peerSends(std::string(9000, 'A'));

            THEN("LineTooLong is reported")
            {
                CHECK(connection.channel->readLine().error().code == ErrorCode::LineTooLong);
            }
        }
    }
}