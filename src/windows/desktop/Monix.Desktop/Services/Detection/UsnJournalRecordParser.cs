using System.Buffers.Binary;
using System.Collections.ObjectModel;

namespace Monix.Desktop.Services.Detection;

[Flags]
public enum UsnChangeReason : uint
{
    None = 0,
    DataOverwrite = 0x00000001,
    DataExtend = 0x00000002,
    DataTruncation = 0x00000004,
    NamedDataOverwrite = 0x00000010,
    NamedDataExtend = 0x00000020,
    NamedDataTruncation = 0x00000040,
    FileCreate = 0x00000100,
    FileDelete = 0x00000200,
    ExtendedAttributesChange = 0x00000400,
    SecurityChange = 0x00000800,
    RenameOldName = 0x00001000,
    RenameNewName = 0x00002000,
    IndexableChange = 0x00004000,
    BasicInfoChange = 0x00008000,
    HardLinkChange = 0x00010000,
    CompressionChange = 0x00020000,
    EncryptionChange = 0x00040000,
    ObjectIdChange = 0x00080000,
    ReparsePointChange = 0x00100000,
    StreamChange = 0x00200000,
    TransactedChange = 0x00400000,
    IntegrityChange = 0x00800000,
    Close = 0x80000000
}

public sealed record UsnJournalRecord(
    ushort MajorVersion,
    ushort MinorVersion,
    string FileReference,
    string ParentFileReference,
    long Usn,
    DateTimeOffset? TimestampUtc,
    UsnChangeReason Reason,
    uint SourceInfo,
    uint SecurityId,
    uint FileAttributes,
    string FileName);

public sealed record UsnParseResult(
    IReadOnlyList<UsnJournalRecord> Records,
    int UnsupportedVersionCount,
    int MalformedRecordCount,
    int BytesConsumed);

/// <summary>
/// Bounds-checked parser for the variable-length records returned by
/// FSCTL_READ_USN_JOURNAL. It deliberately does not resolve paths or actors.
/// </summary>
public static class UsnJournalRecordParser
{
    private const int CommonHeaderLength = 8;
    private const int V2MinimumLength = 60;
    private const int V3MinimumLength = 76;
    private const int MaximumRecordLength = 1024 * 1024;

    public static UsnParseResult Parse(ReadOnlySpan<byte> buffer)
    {
        var records = new List<UsnJournalRecord>();
        var unsupported = 0;
        var malformed = 0;
        var offset = 0;

        while (offset < buffer.Length)
        {
            if (buffer.Length - offset < CommonHeaderLength)
            {
                if (buffer[offset..].IndexOfAnyExcept((byte)0) >= 0)
                    malformed++;
                break;
            }

            var remaining = buffer[offset..];
            var recordLength = BinaryPrimitives.ReadUInt32LittleEndian(remaining);
            var major = BinaryPrimitives.ReadUInt16LittleEndian(remaining[4..]);
            var minor = BinaryPrimitives.ReadUInt16LittleEndian(remaining[6..]);

            if (recordLength == 0 && remaining.IndexOfAnyExcept((byte)0) < 0)
                break;

            if (recordLength < CommonHeaderLength ||
                (recordLength & 7) != 0 ||
                recordLength > MaximumRecordLength ||
                recordLength > (uint)(buffer.Length - offset))
            {
                malformed++;
                break;
            }

            var record = remaining[..checked((int)recordLength)];
            var parsed = major switch
            {
                2 => TryParseV2(record, minor),
                3 => TryParseV3(record, minor),
                _ => null
            };

            if (major is 2 or 3)
            {
                if (parsed is null)
                    malformed++;
                else
                    records.Add(parsed);
            }
            else
            {
                unsupported++;
            }

            offset += checked((int)recordLength);
        }

        return new UsnParseResult(
            new ReadOnlyCollection<UsnJournalRecord>(records),
            unsupported,
            malformed,
            offset);
    }

    private static UsnJournalRecord? TryParseV2(ReadOnlySpan<byte> record, ushort minor)
    {
        if (record.Length < V2MinimumLength)
            return null;

        var nameLength = BinaryPrimitives.ReadUInt16LittleEndian(record[56..]);
        var nameOffset = BinaryPrimitives.ReadUInt16LittleEndian(record[58..]);
        if (!TryReadName(record, nameOffset, nameLength, V2MinimumLength, out var name))
            return null;

        var rawTime = BinaryPrimitives.ReadInt64LittleEndian(record[32..]);
        return new UsnJournalRecord(
            2,
            minor,
            BinaryPrimitives.ReadUInt64LittleEndian(record[8..]).ToString("X16"),
            BinaryPrimitives.ReadUInt64LittleEndian(record[16..]).ToString("X16"),
            BinaryPrimitives.ReadInt64LittleEndian(record[24..]),
            ConvertFileTime(rawTime),
            (UsnChangeReason)BinaryPrimitives.ReadUInt32LittleEndian(record[40..]),
            BinaryPrimitives.ReadUInt32LittleEndian(record[44..]),
            BinaryPrimitives.ReadUInt32LittleEndian(record[48..]),
            BinaryPrimitives.ReadUInt32LittleEndian(record[52..]),
            name);
    }

    private static UsnJournalRecord? TryParseV3(ReadOnlySpan<byte> record, ushort minor)
    {
        if (record.Length < V3MinimumLength)
            return null;

        var nameLength = BinaryPrimitives.ReadUInt16LittleEndian(record[72..]);
        var nameOffset = BinaryPrimitives.ReadUInt16LittleEndian(record[74..]);
        if (!TryReadName(record, nameOffset, nameLength, V3MinimumLength, out var name))
            return null;

        var rawTime = BinaryPrimitives.ReadInt64LittleEndian(record[48..]);
        return new UsnJournalRecord(
            3,
            minor,
            ConvertFileId(record[8..24]),
            ConvertFileId(record[24..40]),
            BinaryPrimitives.ReadInt64LittleEndian(record[40..]),
            ConvertFileTime(rawTime),
            (UsnChangeReason)BinaryPrimitives.ReadUInt32LittleEndian(record[56..]),
            BinaryPrimitives.ReadUInt32LittleEndian(record[60..]),
            BinaryPrimitives.ReadUInt32LittleEndian(record[64..]),
            BinaryPrimitives.ReadUInt32LittleEndian(record[68..]),
            name);
    }

    private static bool TryReadName(
        ReadOnlySpan<byte> record,
        ushort nameOffset,
        ushort nameLength,
        int minimumNameOffset,
        out string name)
    {
        name = string.Empty;
        if ((nameLength & 1) != 0 ||
            nameOffset < minimumNameOffset ||
            nameOffset > record.Length ||
            nameLength > record.Length - nameOffset)
            return false;

        name = System.Text.Encoding.Unicode.GetString(record.Slice(nameOffset, nameLength));
        return true;
    }

    private static string ConvertFileId(ReadOnlySpan<byte> value) =>
        Convert.ToHexString(value);

    private static DateTimeOffset? ConvertFileTime(long value)
    {
        if (value <= 0)
            return null;

        try
        {
            return DateTimeOffset.FromFileTime(value).ToUniversalTime();
        }
        catch (ArgumentOutOfRangeException)
        {
            return null;
        }
    }
}
