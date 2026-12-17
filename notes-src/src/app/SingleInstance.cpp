#include "SingleInstance.h"
#include <QCryptographicHash>
#include <QDir>
#include <QLocalSocket>

SingleInstance::SingleInstance(const QString &directory, QObject *parent) : QObject(parent)
{
    m_name =
        "ClearTodo-" + QCryptographicHash::hash(QDir(directory).absolutePath().toLower().toUtf8(),
                                                QCryptographicHash::Sha256)
                           .toHex()
                           .left(24);
    m_server.setSocketOptions(QLocalServer::UserAccessOption);
    connect(&m_server, &QLocalServer::newConnection, this,
            [this]
            {
                while (auto *socket = m_server.nextPendingConnection())
                {
                    connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
                    auto read = [this, socket]
                    {
                        if (socket->bytesAvailable() > 32)
                        {
                            socket->disconnectFromServer();
                            return;
                        }
                        if (!socket->canReadLine())
                            return;
                        const auto command = socket->readLine().trimmed();
                        if (command == "quick")
                            emit quickAddRequested();
                        else if (command == "show")
                            emit showRequested();
                        else if (command == "exit")
                            emit exitRequested();
                        socket->disconnectFromServer();
                    };
                    connect(socket, &QLocalSocket::readyRead, this, read);
                    read();
                }
            });
}
bool SingleInstance::listen()
{
    return m_server.listen(m_name);
}
bool SingleInstance::notifyExisting(bool quickAdd)
{
    return send(quickAdd ? "quick\n" : "show\n");
}
bool SingleInstance::notifyExit()
{
    return send("exit\n");
}
bool SingleInstance::send(const QByteArray &command)
{
    QLocalSocket socket;
    socket.connectToServer(m_name);
    if (!socket.waitForConnected(1500))
        return false;
    socket.write(command);
    socket.flush();
    return socket.bytesToWrite() == 0 || socket.waitForBytesWritten(1500);
}
