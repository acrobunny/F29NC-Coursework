/***************************************************************************
*
* File: RawReceiver.cpp
* Author: Ewan Begg
* Description: A plain TCP file receiver with no protocol, used as the
*              baseline the library's performance is measured against.
*
***************************************************************************/

#include "RawReceiver.hpp"

#include <iostream>
#include <utility>

#include <boost/asio/buffer.hpp>
#include <boost/asio/ip/address.hpp>

namespace FTP::Apps
{
    using boost::asio::ip::tcp;

    RawReceiver::RawReceiver(std::filesystem::path outputFileIn, const std::string& address, std::uint16_t port)
        : outputFile(std::move(outputFileIn)),
          listener(ioContext, tcp::endpoint(boost::asio::ip::make_address(address), port)),
          connection(ioContext)
    {
        acceptNext();
        worker = std::thread([this]()
        {
            ioContext.run();
        });
    }

    RawReceiver::~RawReceiver()
    {
        /* Ends run() on the worker; anything still pending is dropped with the io_context */
        ioContext.stop();
        worker.join();
    }

    void RawReceiver::acceptNext()
    {
        listener.async_accept(connection, [this](const boost::system::error_code& errorCode)
        {
            if (!errorCode)
            {
                output.open(outputFile, std::ios::binary | std::ios::trunc);
                bytesReceived = 0;
                readNext();
            }
        });
    }

    void RawReceiver::readNext()
    {
        connection.async_read_some(boost::asio::buffer(buffer),
        [this](const boost::system::error_code& errorCode, std::size_t bytesRead)
        {
            if (!errorCode)
            {
                output.write(buffer.data(), static_cast<std::streamsize>(bytesRead));
                bytesReceived += bytesRead;
                readNext();
            }
            else
            {
                /* The sender closed its side (or the connection broke): the file is
                   complete, so close our side too, which tells the sender we have it all */
                output.close();
                boost::system::error_code ignored;
                connection.shutdown(tcp::socket::shutdown_both, ignored);
                connection.close(ignored);
                std::cout << "Raw transfer: " << bytesReceived << " bytes\n" << std::flush;
                acceptNext();
            }
        });
    }
} // namespace FTP::Apps