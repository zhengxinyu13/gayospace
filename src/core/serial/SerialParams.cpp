#include "SerialParams.h"

namespace gayospace::serial {

QStringList SerialParams::validationErrors() const
{
    QStringList errors;
    if (portName.trimmed().isEmpty()) {
        errors << QStringLiteral("port name must not be empty");
    }
    if (baudRate <= 0) {
        errors << QStringLiteral("baud rate must be a positive integer");
    }
    return errors;
}

} // namespace gayospace::serial
