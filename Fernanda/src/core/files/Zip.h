/*
 * Fernanda — A plain-text writing app for fiction, poetry, and long projects
 * Copyright (C) 2026 fairybow
 *
 * <https://fernanda.fairybow.com>
 * <https://github.com/fairybow/Fernanda>
 *
 * This program is free software, redistributable and/or modifiable under the
 * terms of the GNU GPL v3. It's distributed in the hope that it will be useful
 * but without any warranty (even the implied warranty of merchantability or
 * fitness for a particular purpose)
 *
 * See the LICENSE file or visit <https://www.gnu.org/licenses/>
 */

#pragma once

#include <cstddef>
#include <functional>
#include <optional>

#include <QByteArray>
#include <QFile>
#include <QIODevice>
#include <QList>
#include <QMutex>
#include <QMutexLocker>
#include <QSaveFile>
#include <QSet>
#include <QString>
#include <Qt>
#include <QtMinMax>
#include <QtTypes>

#include <miniz.h>

#include <Coco/Debug.h>
#include <Coco/Path.h>

// Zip archives, as stateless free functions over miniz. miniz is built without
// its own file functions, so every archive is read through a QFile and written
// through a QSaveFile, via miniz's read and write callbacks. A file going into
// an archive is read the same way, a piece at a time, so a large one is never
// held in memory whole
namespace Fernanda::Zip {

// A file or folder on disk and the name it takes inside the archive: relative,
// with "/" between folders. A folder entry holds nothing; it keeps a folder in
// the archive, so unpacking makes it even when it's empty. Its name is given
// without a trailing "/", which the archive adds
struct Entry
{
    Coco::Path source{};
    QString name{};
    bool isFolder = false;
};

// What an archive lists for one entry: its name (a folder's without the
// trailing "/"), the size its bytes unpack to, whether it's a folder, and the
// CRC-32 of its bytes, which a zip keeps for every file (0 for a folder)
struct EntryInfo
{
    QString name{};
    qint64 size = 0;
    bool isFolder = false;
    quint32 crc32 = 0;
};

// Is the name one an entry may take? Relative, "/" between folders, and no
// empty, "." or ".." part, so it can't point outside the folder an archive is
// unpacked into. Nor can it begin with a drive letter ("C:x", "C:/x"), which
// Windows reads as a path on that drive. A colon anywhere else is allowed,
// since macOS and Linux file names may hold one
[[nodiscard]] inline bool isEntryName(const QString& name)
{
    if (name.isEmpty() || name.contains(u'\\')) {
        return false;
    }

    if (name.size() >= 2 && name.at(1) == u':') {
        auto first = name.at(0).unicode();
        auto is_drive_letter = (first >= u'a' && first <= u'z') ||
                               (first >= u'A' && first <= u'Z');

        if (is_drive_letter) {
            return false;
        }
    }

    for (const auto& part : name.split(u'/')) {
        if (part.isEmpty() || part == u"." || part == u"..") {
            return false;
        }
    }

    return true;
}

namespace Internal {

// How much of a file fileCrc32 reads at a time
constexpr qint64 CRC_PIECE_BYTES_ = 64 * 1024;

[[nodiscard]] inline bool isCancelled_(const std::function<bool()>& isCancelled)
{
    return isCancelled && isCancelled();
}

// Held while an entry is added, so archives written at once add their entries
// one at a time. miniz stores an entry's time in local time and, outside MSVC,
// finds it with localtime, which returns one buffer shared by every thread
[[nodiscard]] inline QMutex& entryMutex_()
{
    static QMutex mutex{};
    return mutex;
}

// miniz asks for reads and writes at file offsets. It writes an entry's
// header, then its data, then goes back to fill the header in, so the write
// side seeks too. Either returns the bytes moved, and 0 on failure, which
// miniz treats as an error
inline std::size_t
readFromDevice_(void* device, mz_uint64 offset, void* buffer, std::size_t size)
{
    auto file = static_cast<QIODevice*>(device);
    auto position = static_cast<qint64>(offset);

    if (file->pos() != position && !file->seek(position)) {
        return 0;
    }

    auto read = file->read(static_cast<char*>(buffer), qint64(size));
    return read < 0 ? 0 : std::size_t(read);
}

inline std::size_t writeToDevice_(
    void* device,
    mz_uint64 offset,
    const void* buffer,
    std::size_t size)
{
    auto file = static_cast<QIODevice*>(device);
    auto position = static_cast<qint64>(offset);

    if (file->pos() != position && !file->seek(position)) {
        return 0;
    }

    auto written = file->write(static_cast<const char*>(buffer), qint64(size));
    return written == qint64(size) ? size : 0;
}

// A file being added, read as miniz compresses it. size is the file's size
// when its entry began: a file that grows meanwhile is taken up to that size,
// and one that shrinks ends where it now ends, so the entry holds the file as
// it was read. miniz takes a read of 0 bytes as the end of the file, not a
// failure, so a failed read or a stop asked for sets failed, and the entry is
// refused afterward
struct FileReader_
{
    QFile* file = nullptr;
    qint64 size = 0;
    const std::function<bool()>* isCancelled = nullptr;
    bool failed = false;
};

inline std::size_t
readFromFile_(void* reader, mz_uint64 offset, void* buffer, std::size_t size)
{
    auto source = static_cast<FileReader_*>(reader);
    auto position = static_cast<qint64>(offset);

    if (isCancelled_(*source->isCancelled)) {
        source->failed = true;
        return 0;
    }

    if (position >= source->size) {
        return 0;
    }

    auto file = source->file;

    if (file->pos() != position && !file->seek(position)) {
        source->failed = true;
        return 0;
    }

    auto wanted = qMin(qint64(size), source->size - position);
    auto read = file->read(static_cast<char*>(buffer), wanted);

    if (read < 0) {
        source->failed = true;
        return 0;
    }

    return std::size_t(read);
}

[[nodiscard]] inline QString lastError_(mz_zip_archive& zip)
{
    return QString::fromUtf8(
        mz_zip_get_error_string(mz_zip_get_last_error(&zip)));
}

// An entry keeps its file's or folder's modification time, to the second
[[nodiscard]] inline MZ_TIME_T modifiedTime_(const Coco::Path& source)
{
    return static_cast<MZ_TIME_T>(source.lastModifiedEpochMs() / 1000);
}

[[nodiscard]] inline bool addFile_(
    mz_zip_archive& zip,
    const Entry& entry,
    const std::function<bool()>& isCancelled)
{
    QFile file(entry.source.toQString());

    if (!file.open(QIODevice::ReadOnly)) {
        WARN(
            "Failed to open {} for zipping (Error: {})!",
            entry.source,
            file.errorString());
        return false;
    }

    FileReader_ reader{ &file, file.size(), &isCancelled };
    auto name = entry.name.toUtf8();
    auto modified = modifiedTime_(entry.source);

    auto added = mz_zip_writer_add_read_buf_callback(
        &zip,
        name.constData(),
        readFromFile_,
        &reader,
        mz_uint64(reader.size),
        &modified,
        nullptr,
        0,
        MZ_DEFAULT_LEVEL,
        nullptr,
        0,
        nullptr,
        0);

    if (reader.failed) {
        if (!isCancelled_(isCancelled)) {
            WARN(
                "Failed to read {} for zipping (Error: {})!",
                entry.source,
                file.errorString());
        }

        return false;
    }

    if (!added) {
        WARN(
            "Failed to add {} to a zip as {} (Error: {})!",
            entry.source,
            entry.name,
            lastError_(zip));
        return false;
    }

    return true;
}

[[nodiscard]] inline bool addFolder_(mz_zip_archive& zip, const Entry& entry)
{
    if (!entry.source.isDir()) {
        WARN("Folder {} not found for zipping!", entry.source);
        return false;
    }

    auto name = (entry.name + u'/').toUtf8();
    auto modified = modifiedTime_(entry.source);

    if (!mz_zip_writer_add_mem_ex_v2(
            &zip,
            name.constData(),
            nullptr,
            0,
            nullptr,
            0,
            MZ_NO_COMPRESSION,
            0,
            0,
            &modified,
            nullptr,
            0,
            nullptr,
            0)) {
        WARN(
            "Failed to add folder {} to a zip as {} (Error: {})!",
            entry.source,
            entry.name,
            lastError_(zip));
        return false;
    }

    return true;
}

[[nodiscard]] inline bool addEntry_(
    mz_zip_archive& zip,
    const Entry& entry,
    const std::function<bool()>& isCancelled)
{
    if (!isEntryName(entry.name)) {
        ASSERT(false, "Invalid zip entry name: {}!", entry.name);
        WARN("Invalid zip entry name: {}!", entry.name);
        return false;
    }

    if (isCancelled_(isCancelled)) {
        return false;
    }

    QMutexLocker lock(&entryMutex_());

    return entry.isFolder ? addFolder_(zip, entry)
                          : addFile_(zip, entry, isCancelled);
}

// A name used twice is refused, since miniz would write both entries and a
// reader finds only one. A file and a folder count as the same name, since
// unpacking can't make both. Names are matched exactly: two that differ only
// in letter case are two files on macOS and Linux
[[nodiscard]] inline bool addEntries_(
    mz_zip_archive& zip,
    const QList<Entry>& entries,
    const std::function<bool()>& isCancelled)
{
    QSet<QString> names{};

    for (const auto& entry : entries) {
        if (names.contains(entry.name)) {
            ASSERT(false, "Zip entry name used twice: {}!", entry.name);
            WARN("Zip entry name used twice: {}!", entry.name);
            return false;
        }

        names.insert(entry.name);

        if (!addEntry_(zip, entry, isCancelled)) {
            return false;
        }
    }

    if (!mz_zip_writer_finalize_archive(&zip)) {
        WARN("Failed to finish a zip (Error: {})!", lastError_(zip));
        return false;
    }

    return true;
}

// Opens the archive through file and readies zip to read it. When this
// succeeds, the caller ends the reader (mz_zip_reader_end)
[[nodiscard]] inline bool
beginReading_(mz_zip_archive& zip, QFile& file, const Coco::Path& archive)
{
    if (!file.open(QIODevice::ReadOnly)) {
        WARN(
            "Failed to open {} for reading (Error: {})!",
            archive,
            file.errorString());
        return false;
    }

    zip.m_pRead = readFromDevice_;
    zip.m_pIO_opaque = &file;

    if (!mz_zip_reader_init(&zip, mz_uint64(file.size()), 0)) {
        WARN(
            "Failed to read {} as a zip (Error: {})!",
            archive,
            lastError_(zip));
        return false;
    }

    return true;
}

[[nodiscard]] inline std::optional<QByteArray> extract_(
    mz_zip_archive& zip,
    const QString& name,
    Qt::CaseSensitivity caseSensitivity,
    qint64 maxSize)
{
    auto utf8_name = name.toUtf8();
    auto flags = caseSensitivity == Qt::CaseSensitive
                     ? mz_uint(MZ_ZIP_FLAG_CASE_SENSITIVE)
                     : mz_uint(0);
    auto index =
        mz_zip_reader_locate_file(&zip, utf8_name.constData(), nullptr, flags);

    if (index < 0) {
        DEBUG("No entry named {} in the zip", name);
        return std::nullopt;
    }

    auto file_index = mz_uint(index);
    mz_zip_archive_file_stat stat{};

    if (!mz_zip_reader_file_stat(&zip, file_index, &stat)) {
        WARN("Failed to read zip entry {} (Error: {})!", name, lastError_(zip));
        return std::nullopt;
    }

    if (stat.m_is_directory) {
        DEBUG("Zip entry {} is a folder", name);
        return std::nullopt;
    }

    if (stat.m_uncomp_size > mz_uint64(maxSize)) {
        WARN(
            "Zip entry {} declares {} bytes, over the {} allowed!",
            name,
            stat.m_uncomp_size,
            maxSize);
        return std::nullopt;
    }

    if (stat.m_uncomp_size == 0) {
        return QByteArray{};
    }

    QByteArray data(qsizetype(stat.m_uncomp_size), Qt::Uninitialized);

    if (!mz_zip_reader_extract_to_mem(
            &zip,
            file_index,
            data.data(),
            std::size_t(data.size()),
            0)) {
        WARN(
            "Failed to extract zip entry {} (Error: {})!",
            name,
            lastError_(zip));
        return std::nullopt;
    }

    return data;
}

// The name is asked for on its own, rather than taken from the entry's stat,
// which cuts a name at miniz's fixed buffer
[[nodiscard]] inline std::optional<QList<EntryInfo>>
list_(mz_zip_archive& zip, const Coco::Path& archive)
{
    QList<EntryInfo> infos{};
    auto count = mz_zip_reader_get_num_files(&zip);
    infos.reserve(qsizetype(count));

    for (mz_uint i = 0; i < count; ++i) {
        mz_zip_archive_file_stat stat{};
        auto size_with_end = mz_zip_reader_get_filename(&zip, i, nullptr, 0);

        if (size_with_end == 0 || !mz_zip_reader_file_stat(&zip, i, &stat)) {
            WARN(
                "Failed to read entry {} of {} (Error: {})!",
                i,
                archive,
                lastError_(zip));
            return std::nullopt;
        }

        QByteArray utf8_name(qsizetype(size_with_end), Qt::Uninitialized);
        mz_zip_reader_get_filename(&zip, i, utf8_name.data(), size_with_end);
        utf8_name.chop(1);

        auto name = QString::fromUtf8(utf8_name);
        auto is_folder = stat.m_is_directory != 0;

        if (is_folder && name.endsWith(u'/')) {
            name.chop(1);
        }

        infos << EntryInfo{ name,
                            qint64(stat.m_uncomp_size),
                            is_folder,
                            quint32(stat.m_crc32) };
    }

    return infos;
}

} // namespace Internal

// Writes the entries, in order, to a new archive at the path, replacing any
// archive there. Each name must pass isEntryName and be used once. All or
// nothing: if any entry fails, nothing is written and an existing archive is
// left as it was. The archive's folder must exist.
//
// isCancelled, when given, is asked before each entry and between the pieces
// of each file, from the thread doing the write; once it answers true, the
// write stops and fails, writing nothing
inline bool write(
    const Coco::Path& archive,
    const QList<Entry>& entries,
    const std::function<bool()>& isCancelled)
{
    if (archive.isEmpty()) {
        DEBUG("Path empty!");
        return false;
    }

    // Uncommitted, a QSaveFile removes its temporary file when it's destroyed
    QSaveFile file(archive.toQString());

    if (!file.open(QIODevice::WriteOnly)) {
        WARN(
            "Failed to open {} for writing (Error: {})!",
            archive,
            file.errorString());
        return false;
    }

    mz_zip_archive zip{};
    zip.m_pWrite = Internal::writeToDevice_;
    zip.m_pIO_opaque = &file;

    if (!mz_zip_writer_init(&zip, 0)) {
        WARN(
            "Failed to start a zip at {} (Error: {})!",
            archive,
            Internal::lastError_(zip));
        return false;
    }

    auto added = Internal::addEntries_(zip, entries, isCancelled);
    mz_zip_writer_end(&zip);

    if (!added) {
        if (Internal::isCancelled_(isCancelled)) {
            DEBUG("Stopped writing the zip at {}", archive);
        } else {
            WARN("Failed to write the zip at {}!", archive);
        }

        return false;
    }

    if (!file.commit()) {
        WARN(
            "Failed to commit the zip at {} (Error: {})!",
            archive,
            file.errorString());
        return false;
    }

    return true;
}

// As above, for a write that is never stopped partway
inline bool write(const Coco::Path& archive, const QList<Entry>& entries)
{
    return write(archive, entries, {});
}

// The CRC-32 of the file's bytes, as a zip keeps it for an entry. Read a piece
// at a time, so a large file is never held in memory whole. nullopt when the
// file can't be read. isCancelled, when given, is asked before each piece;
// once it answers true, this returns nullopt
inline std::optional<quint32>
fileCrc32(const Coco::Path& file, const std::function<bool()>& isCancelled)
{
    QFile source(file.toQString());

    if (!source.open(QIODevice::ReadOnly)) {
        WARN(
            "Failed to open {} for a CRC-32 (Error: {})!",
            file,
            source.errorString());
        return std::nullopt;
    }

    auto crc = mz_ulong(MZ_CRC32_INIT);
    QByteArray piece(qsizetype(Internal::CRC_PIECE_BYTES_), Qt::Uninitialized);

    while (true) {
        if (Internal::isCancelled_(isCancelled)) {
            return std::nullopt;
        }

        auto read = source.read(piece.data(), piece.size());

        if (read < 0) {
            WARN(
                "Failed to read {} for a CRC-32 (Error: {})!",
                file,
                source.errorString());
            return std::nullopt;
        }

        if (read == 0) {
            break;
        }

        crc = mz_crc32(
            crc,
            reinterpret_cast<const unsigned char*>(piece.constData()),
            std::size_t(read));
    }

    return quint32(crc);
}

// Every entry the archive lists, in the archive's order. nullopt when the
// archive can't be read. Only the archive's directory is read: nothing is
// unpacked
inline std::optional<QList<EntryInfo>> listEntries(const Coco::Path& archive)
{
    if (archive.isEmpty()) {
        DEBUG("Path empty!");
        return std::nullopt;
    }

    QFile file(archive.toQString());
    mz_zip_archive zip{};

    if (!Internal::beginReading_(zip, file, archive)) {
        return std::nullopt;
    }

    auto infos = Internal::list_(zip, archive);
    mz_zip_reader_end(&zip);

    return infos;
}

// The named entry's bytes. With Qt::CaseInsensitive, letter case is ignored
// in ASCII letters only, as the Open Packaging Conventions compare a Word
// file's part names; if two entries differ only in case, either may be found.
// nullopt when the archive can't be read, has no such entry, or declares the
// entry larger than maxSize bytes. The declared size is checked before
// anything is allocated, so an archive from outside Fernanda can't make it
// decompress more than the caller allows
inline std::optional<QByteArray> readEntry(
    const Coco::Path& archive,
    const QString& name,
    Qt::CaseSensitivity caseSensitivity,
    qint64 maxSize)
{
    ASSERT(maxSize >= 0, "maxSize can't be negative!");

    if (archive.isEmpty()) {
        DEBUG("Path empty!");
        return std::nullopt;
    }

    QFile file(archive.toQString());
    mz_zip_archive zip{};

    if (!Internal::beginReading_(zip, file, archive)) {
        return std::nullopt;
    }

    auto data = Internal::extract_(zip, name, caseSensitivity, maxSize);
    mz_zip_reader_end(&zip);

    return data;
}

} // namespace Fernanda::Zip
