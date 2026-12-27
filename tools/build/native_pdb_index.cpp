// Extract symbol, line and type information from a native Microsoft PDB.
#include "llvm/ADT/APSInt.h"
#if __has_include("llvm/ADT/Enum.h")
#include "llvm/ADT/Enum.h"
#endif
#include "llvm/DebugInfo/CodeView/CVTypeVisitor.h"
#include "llvm/DebugInfo/CodeView/DebugLinesSubsection.h"
#include "llvm/DebugInfo/CodeView/EnumTables.h"
#include "llvm/DebugInfo/CodeView/LazyRandomTypeCollection.h"
#include "llvm/DebugInfo/CodeView/SymbolDeserializer.h"
#include "llvm/DebugInfo/CodeView/SymbolRecord.h"
#include "llvm/DebugInfo/CodeView/TypeDeserializer.h"
#include "llvm/DebugInfo/CodeView/TypeRecord.h"
#include "llvm/DebugInfo/CodeView/TypeVisitorCallbacks.h"
#include "llvm/DebugInfo/PDB/IPDBSession.h"
#include "llvm/DebugInfo/PDB/Native/DbiModuleList.h"
#include "llvm/DebugInfo/PDB/Native/DbiStream.h"
#include "llvm/DebugInfo/PDB/Native/GlobalsStream.h"
#include "llvm/DebugInfo/PDB/Native/ISectionContribVisitor.h"
#include "llvm/DebugInfo/PDB/Native/InputFile.h"
#include "llvm/DebugInfo/PDB/Native/InfoStream.h"
#include "llvm/DebugInfo/PDB/Native/NativeSession.h"
#include "llvm/DebugInfo/PDB/Native/PDBFile.h"
#include "llvm/DebugInfo/PDB/Native/PublicsStream.h"
#include "llvm/DebugInfo/PDB/Native/RawTypes.h"
#include "llvm/DebugInfo/PDB/Native/SymbolStream.h"
#include "llvm/DebugInfo/PDB/Native/TpiStream.h"
#include "llvm/DebugInfo/PDB/PDB.h"
#include "llvm/Support/BinaryStreamReader.h"
#include "llvm/Support/Error.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/ScopedPrinter.h"
#include "llvm/Support/raw_ostream.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace llvm;
using namespace llvm::codeview;
using namespace llvm::pdb;

namespace {

json::Value jsonString(StringRef value) { return value.str(); }

uint32_t typeIndex(TypeIndex value) { return value.getIndex(); }

bool hasFlag(ProcSymFlags value, ProcSymFlags flag) {
  return (value & flag) != ProcSymFlags::None;
}

bool hasFlag(ModifierOptions value, ModifierOptions flag) {
  return (value & flag) != ModifierOptions::None;
}

std::string lower(StringRef value) {
  std::string result = value.str();
  std::transform(result.begin(), result.end(), result.begin(),
                 [](unsigned char c) { return std::tolower(c); });
  return result;
}

std::string registerName(RegisterId value) {
  uint16_t raw = static_cast<uint16_t>(value);
  for (const auto &entry : getRegisterNames(CPUType::Intel80386))
#if __has_include("llvm/ADT/Enum.h")
    if (entry.value() == raw)
      return lower(entry.name());
#else
    if (entry.Value == raw)
      return lower(entry.Name);
#endif
  return std::to_string(raw);
}

std::string stackLocation(int32_t offset) {
  return lower(formatv("[{0:X-8}]", static_cast<uint32_t>(offset)).str());
}

StringRef callType(CallingConvention value) {
  switch (value) {
  case CallingConvention::NearC:
    return "C Near";
  case CallingConvention::FarC:
    return "C Far";
  case CallingConvention::NearPascal:
    return "Pascal Near";
  case CallingConvention::FarPascal:
    return "Pascal Far";
  case CallingConvention::NearFast:
    return "Fast Near";
  case CallingConvention::FarFast:
    return "Fast Far";
  case CallingConvention::NearStdCall:
    return "STD Near";
  case CallingConvention::FarStdCall:
    return "STD Far";
  case CallingConvention::ThisCall:
    return "ThisCall";
  default:
    return "Unknown";
  }
}

StringRef procedureKind(SymbolKind value) {
  switch (value) {
  case SymbolKind::S_GPROC32:
  case SymbolKind::S_GPROC32_ID:
    return "S_GPROC32";
  default:
    return "S_LPROC32";
  }
}

StringRef pointerType(const PointerRecord &record) {
  switch (record.getMode()) {
  case PointerMode::LValueReference:
    return "L-value Reference";
  case PointerMode::RValueReference:
    return "R-value Reference";
  case PointerMode::PointerToDataMember:
    return "Pointer to member";
  case PointerMode::PointerToMemberFunction:
    return "Pointer to member function";
  case PointerMode::Pointer:
    if (record.isConst() && record.isVolatile())
      return "volatile const Pointer";
    if (record.isConst())
      return "const Pointer";
    if (record.isVolatile())
      return "volatile Pointer";
    return "Pointer";
  }
  return "Pointer";
}

std::string modifierText(ModifierOptions options) {
  std::string result;
  auto append = [&](StringRef value) {
    if (!result.empty())
      result += ' ';
    result += value;
  };
  if (hasFlag(options, ModifierOptions::Const))
    append("const");
  if (hasFlag(options, ModifierOptions::Volatile))
    append("volatile");
  if (hasFlag(options, ModifierOptions::Unaligned))
    append("unaligned");
  return result;
}

template <typename Record> Expected<Record> deserializeSymbol(CVSymbol symbol) {
  return SymbolDeserializer::deserializeAs<Record>(symbol);
}

template <typename Record> Expected<Record> deserializeType(CVType &type) {
  Record record(static_cast<TypeRecordKind>(type.kind()));
  if (Error error = TypeDeserializer::deserializeAs(type, record))
    return std::move(error);
  return record;
}

class ContributionCollector final : public ISectionContribVisitor {
public:
  void visit(const SectionContrib &value) override { add(value); }
  void visit(const SectionContrib2 &value) override { add(value.Base); }

  json::Array values;

private:
  void add(const SectionContrib &value) {
    values.push_back(json::Object{
        {"module", uint32_t(value.Imod) + 1},
        {"section", uint32_t(value.ISect)},
        {"offset", int64_t(int32_t(value.Off))},
        {"size", int64_t(int32_t(value.Size))},
    });
  }
};

class FieldListCollector final : public TypeVisitorCallbacks {
public:
  Error visitKnownMember(CVMemberRecord &, DataMemberRecord &record) override {
    members.push_back(json::Object{
        {"offset", record.getFieldOffset()},
        {"name", jsonString(record.getName())},
        {"type", typeIndex(record.getType())},
    });
    return Error::success();
  }

  Error visitKnownMember(CVMemberRecord &, BaseClassRecord &record) override {
    bases.push_back(json::Object{
        {"type", typeIndex(record.getBaseType())},
        {"offset", record.getBaseOffset()},
    });
    return Error::success();
  }

  Error visitKnownMember(CVMemberRecord &member,
                         VirtualBaseClassRecord &record) override {
    virtualBases.push_back(json::Object{
        {"type", typeIndex(record.getBaseType())},
        {"index", record.getVTableIndex()},
        {"offset", record.getVBPtrOffset()},
        {"direct", member.Kind == TypeLeafKind::LF_VBCLASS},
    });
    return Error::success();
  }

  Error visitKnownMember(CVMemberRecord &, VFPtrRecord &) override {
    hasVftable = true;
    return Error::success();
  }

  Error visitKnownMember(CVMemberRecord &, EnumeratorRecord &record) override {
    variants.push_back(json::Object{
        {"name", jsonString(record.getName())},
        {"value", record.getValue().getExtValue()},
    });
    return Error::success();
  }

  Error visitKnownMember(CVMemberRecord &,
                         ListContinuationRecord &record) override {
    continuations.push_back(typeIndex(record.getContinuationIndex()));
    return Error::success();
  }

  json::Array members;
  json::Array bases;
  json::Array virtualBases;
  json::Array variants;
  std::vector<uint32_t> continuations;
  bool hasVftable = false;
};

Error collectFieldList(LazyRandomTypeCollection &types, TypeIndex index,
                       FieldListCollector &output) {
  CVType type = types.getType(index);
  Expected<FieldListRecord> record = deserializeType<FieldListRecord>(type);
  if (!record)
    return record.takeError();
  if (Error error = visitMemberRecordStream(record->Data, output))
    return error;
  for (uint32_t continuation : output.continuations)
    if (Error error = collectFieldList(types, TypeIndex(continuation), output))
      return error;
  return Error::success();
}

bool isForwardType(CVType &type) {
  switch (type.kind()) {
  case TypeLeafKind::LF_CLASS:
  case TypeLeafKind::LF_STRUCTURE: {
    Expected<ClassRecord> record = deserializeType<ClassRecord>(type);
    return record && record->isForwardRef();
  }
  case TypeLeafKind::LF_ENUM: {
    Expected<EnumRecord> record = deserializeType<EnumRecord>(type);
    return record && record->isForwardRef();
  }
  case TypeLeafKind::LF_UNION: {
    Expected<UnionRecord> record = deserializeType<UnionRecord>(type);
    return record && record->isForwardRef();
  }
  default:
    return false;
  }
}

void addForwardTarget(TpiStream &tpi, TypeIndex index, StringRef name,
                      TypeLeafKind kind, json::Object &output) {
  std::vector<TypeIndex> candidates = tpi.findRecordsByName(name);
  for (TypeIndex candidate : reverse(candidates)) {
    if (candidate == index)
      continue;
    CVType type = tpi.getType(candidate);
    if (type.kind() == kind && !isForwardType(type)) {
      output["udt"] = typeIndex(candidate);
      return;
    }
  }
}

Expected<json::Object>
decodeType(TpiStream &tpi, LazyRandomTypeCollection &types, TypeIndex index) {
  CVType type = types.getType(index);
  json::Object output{{"id", typeIndex(index)}};

  switch (type.kind()) {
  case TypeLeafKind::LF_MODIFIER: {
    Expected<ModifierRecord> record = deserializeType<ModifierRecord>(type);
    if (!record)
      return record.takeError();
    output["type"] = "LF_MODIFIER";
    output["is_forward_ref"] = true;
    output["modifies"] = typeIndex(record->getModifiedType());
    output["modification"] = modifierText(record->getModifiers());
    break;
  }
  case TypeLeafKind::LF_ARRAY: {
    Expected<ArrayRecord> record = deserializeType<ArrayRecord>(type);
    if (!record)
      return record.takeError();
    output["type"] = "LF_ARRAY";
    output["array_type"] = typeIndex(record->getElementType());
    output["size"] = record->getSize();
    break;
  }
  case TypeLeafKind::LF_FIELDLIST: {
    FieldListCollector fields;
    if (Error error = collectFieldList(types, index, fields))
      return std::move(error);
    output["type"] = "LF_FIELDLIST";
    if (fields.hasVftable)
      fields.members.insert(
          fields.members.begin(),
          json::Object{{"offset", 0}, {"name", "vftable"}, {"type", 0x0403}});
    if (!fields.members.empty())
      output["members"] = std::move(fields.members);
    if (!fields.bases.empty())
      output["super"] = std::move(fields.bases);
    if (!fields.virtualBases.empty())
      output["vbase"] = std::move(fields.virtualBases);
    if (!fields.variants.empty())
      output["variants"] = std::move(fields.variants);
    break;
  }
  case TypeLeafKind::LF_ARGLIST: {
    Expected<ArgListRecord> record = deserializeType<ArgListRecord>(type);
    if (!record)
      return record.takeError();
    json::Array args;
    for (TypeIndex argument : record->getIndices())
      args.push_back(typeIndex(argument));
    output["type"] = "LF_ARGLIST";
    output["argcount"] = uint64_t(args.size());
    if (!args.empty())
      output["args"] = std::move(args);
    break;
  }
  case TypeLeafKind::LF_MFUNCTION: {
    Expected<MemberFunctionRecord> record =
        deserializeType<MemberFunctionRecord>(type);
    if (!record)
      return record.takeError();
    output["type"] = "LF_MFUNCTION";
    output["return_type"] = typeIndex(record->getReturnType());
    output["class_type"] = typeIndex(record->getClassType());
    output["this_type"] = typeIndex(record->getThisType());
    output["call_type"] = jsonString(callType(record->getCallConv()));
    output["func_attr"] = uint32_t(record->getOptions());
    output["num_params"] = record->getParameterCount();
    output["arg_list_type"] = typeIndex(record->getArgumentList());
    output["this_adjust"] = record->getThisPointerAdjustment();
    break;
  }
  case TypeLeafKind::LF_PROCEDURE: {
    Expected<ProcedureRecord> record = deserializeType<ProcedureRecord>(type);
    if (!record)
      return record.takeError();
    output["type"] = "LF_PROCEDURE";
    output["return_type"] = typeIndex(record->getReturnType());
    output["call_type"] = jsonString(callType(record->getCallConv()));
    output["func_attr"] = uint32_t(record->getOptions());
    output["num_params"] = record->getParameterCount();
    output["arg_list_type"] = typeIndex(record->getArgumentList());
    break;
  }
  case TypeLeafKind::LF_CLASS:
  case TypeLeafKind::LF_STRUCTURE: {
    Expected<ClassRecord> record = deserializeType<ClassRecord>(type);
    if (!record)
      return record.takeError();
    output["type"] =
        type.kind() == TypeLeafKind::LF_CLASS ? "LF_CLASS" : "LF_STRUCTURE";
    output["name"] = jsonString(record->getName());
    output["size"] = record->getSize();
    if (record->isForwardRef()) {
      output["is_forward_ref"] = true;
      addForwardTarget(tpi, index, record->getName(), type.kind(), output);
    } else {
      output["field_list_type"] = typeIndex(record->getFieldList());
    }
    break;
  }
  case TypeLeafKind::LF_POINTER: {
    Expected<PointerRecord> record = deserializeType<PointerRecord>(type);
    if (!record)
      return record.takeError();
    output["type"] = "LF_POINTER";
    output["element_type"] = typeIndex(record->getReferentType());
    output["pointer_type"] = jsonString(pointerType(*record));
    if (record->getSize())
      output["size"] = record->getSize();
    if (record->getPointerKind() == PointerKind::Near32)
      output["pointer_width"] = 4;
    else if (record->getPointerKind() == PointerKind::Near64)
      output["pointer_width"] = 8;
    if (record->isPointerToMember())
      output["containing_class"] =
          typeIndex(record->getMemberInfo().getContainingType());
    break;
  }
  case TypeLeafKind::LF_ENUM: {
    Expected<EnumRecord> record = deserializeType<EnumRecord>(type);
    if (!record)
      return record.takeError();
    output["type"] = "LF_ENUM";
    output["name"] = jsonString(record->getName());
    output["num_members"] = record->getMemberCount();
    output["underlying_type"] = typeIndex(record->getUnderlyingType());
    output["field_list_type"] = typeIndex(record->getFieldList());
    if (record->isNested())
      output["is_nested"] = true;
    if (record->isForwardRef()) {
      output["is_forward_ref"] = true;
      addForwardTarget(tpi, index, record->getName(), type.kind(), output);
    }
    break;
  }
  case TypeLeafKind::LF_UNION: {
    Expected<UnionRecord> record = deserializeType<UnionRecord>(type);
    if (!record)
      return record.takeError();
    output["type"] = "LF_UNION";
    output["name"] = jsonString(record->getName());
    output["size"] = record->getSize();
    if (record->isForwardRef()) {
      output["is_forward_ref"] = true;
      addForwardTarget(tpi, index, record->getName(), type.kind(), output);
    } else {
      output["field_list_type"] = typeIndex(record->getFieldList());
    }
    break;
  }
  case TypeLeafKind::LF_BITFIELD: {
    Expected<BitFieldRecord> record = deserializeType<BitFieldRecord>(type);
    if (!record)
      return record.takeError();
    output["type"] = "LF_BITFIELD";
    output["bit_start"] = record->getBitOffset();
    output["bit_count"] = record->getBitSize();
    output["bit_type"] = typeIndex(record->getType());
    break;
  }
  default:
    output.clear();
    break;
  }

  return output;
}

Expected<json::Array> collectTypes(InputFile &input, TpiStream &tpi) {
  tpi.buildHashMap();
  LazyRandomTypeCollection &types = input.types();
  json::Array output;
  for (std::optional<TypeIndex> index = types.getFirst(); index;
       index = types.getNext(*index)) {
    Expected<json::Object> type = decodeType(tpi, types, *index);
    if (!type)
      return type.takeError();
    if (!type->empty())
      output.push_back(std::move(*type));
  }
  return output;
}

Expected<json::Array> collectPublics(PDBFile &file) {
  SymbolStream &symbols = cantFail(file.getPDBSymbolStream());
  PublicsStream &publics = cantFail(file.getPDBPublicsStream());
  json::Array output;
  for (uint32_t offset : publics.getPublicsTable()) {
    CVSymbol symbol = symbols.readRecord(offset);
    if (symbol.kind() != SymbolKind::S_PUB32)
      continue;
    Expected<PublicSym32> record = deserializeSymbol<PublicSym32>(symbol);
    if (!record)
      return record.takeError();
    output.push_back(json::Object{
        {"type", "S_PUB32"},
        {"section", record->Segment},
        {"offset", record->Offset},
        {"flags", uint32_t(record->Flags)},
        {"name", jsonString(record->Name)},
    });
  }
  return output;
}

Expected<json::Array> collectGlobals(PDBFile &file) {
  SymbolStream &symbols = cantFail(file.getPDBSymbolStream());
  GlobalsStream &globals = cantFail(file.getPDBGlobalsStream());
  json::Array output;
  for (uint32_t offset : globals.getGlobalsTable()) {
    CVSymbol symbol = symbols.readRecord(offset);
    if (symbol.kind() != SymbolKind::S_GDATA32 &&
        symbol.kind() != SymbolKind::S_LDATA32)
      continue;
    Expected<DataSym> record = deserializeSymbol<DataSym>(symbol);
    if (!record)
      return record.takeError();
    output.push_back(json::Object{
        {"section", record->Segment},
        {"offset", record->DataOffset},
        {"type", typeIndex(record->Type)},
        {"name", jsonString(record->Name)},
        {"is_global", symbol.kind() == SymbolKind::S_GDATA32},
    });
  }
  return output;
}

struct FunctionRecord {
  std::string type;
  uint32_t module = 0;
  uint16_t section = 0;
  uint32_t offset = 0;
  uint32_t size = 0;
  uint32_t functionType = 0;
  std::string name;
  bool framePointerPresent = false;
  json::Array symbols;
  json::Array staticVariables;

  json::Object toJson() && {
    return json::Object{
        {"type", std::move(type)},
        {"module", module},
        {"section", section},
        {"offset", offset},
        {"size", size},
        {"func_type", functionType},
        {"name", std::move(name)},
        {"frame_pointer_present", framePointerPresent},
        {"symbols", std::move(symbols)},
        {"static_variables", std::move(staticVariables)},
    };
  }
};

Expected<json::Array> collectFunctions(InputFile &input, DbiStream &dbi) {
  json::Array output;
  const DbiModuleList &modules = dbi.modules();
  for (uint32_t index = 0; index < modules.getModuleCount(); ++index) {
    SymbolGroup group(&input, index);
    if (!group.hasDebugStream())
      continue;

    const ModuleDebugStreamRef &module = group.getPdbModuleStream();
    bool hadError = false;
    std::optional<FunctionRecord> current;
    unsigned blockLevel = 0;
    for (CVSymbol symbol : module.symbols(&hadError)) {
      switch (symbol.kind()) {
      case SymbolKind::S_GPROC32:
      case SymbolKind::S_LPROC32:
      case SymbolKind::S_GPROC32_ID:
      case SymbolKind::S_LPROC32_ID:
      case SymbolKind::S_LPROC32_DPC:
      case SymbolKind::S_LPROC32_DPC_ID: {
        if (current)
          output.push_back(std::move(*current).toJson());
        Expected<ProcSym> record = deserializeSymbol<ProcSym>(symbol);
        if (!record)
          return record.takeError();
        current.emplace();
        current->type = procedureKind(symbol.kind()).str();
        current->module = index + 1;
        current->section = record->Segment;
        current->offset = record->CodeOffset;
        current->size = record->CodeSize;
        current->functionType = typeIndex(record->FunctionType);
        current->name = record->Name.str();
        current->framePointerPresent =
            hasFlag(record->Flags, ProcSymFlags::HasFP);
        blockLevel = 0;
        break;
      }
      case SymbolKind::S_BLOCK32:
        if (current)
          ++blockLevel;
        break;
      case SymbolKind::S_END:
        if (current && blockLevel > 0) {
          --blockLevel;
        } else if (current) {
          output.push_back(std::move(*current).toJson());
          current.reset();
        }
        break;
      case SymbolKind::S_BPREL32: {
        if (!current)
          break;
        Expected<BPRelativeSym> record =
            deserializeSymbol<BPRelativeSym>(symbol);
        if (!record)
          return record.takeError();
        current->symbols.push_back(json::Object{
            {"symbol_type", "S_BPREL32"},
            {"location", stackLocation(record->Offset)},
            {"data_type", typeIndex(record->Type)},
            {"name", jsonString(record->Name)},
        });
        break;
      }
      case SymbolKind::S_REGISTER: {
        if (!current)
          break;
        Expected<RegisterSym> record = deserializeSymbol<RegisterSym>(symbol);
        if (!record)
          return record.takeError();
        current->symbols.push_back(json::Object{
            {"symbol_type", "S_REGISTER"},
            {"location", registerName(record->Register)},
            {"data_type", typeIndex(record->Index)},
            {"name", jsonString(record->Name)},
        });
        break;
      }
      case SymbolKind::S_LDATA32: {
        if (!current)
          break;
        Expected<DataSym> record = deserializeSymbol<DataSym>(symbol);
        if (!record)
          return record.takeError();
        if (record->Name.empty() || record->Type == TypeIndex::None())
          break;
        current->staticVariables.push_back(json::Object{
            {"section", record->Segment},
            {"offset", record->DataOffset},
            {"type", typeIndex(record->Type)},
            {"name", jsonString(record->Name)},
        });
        break;
      }
      default:
        break;
      }
    }
    if (hadError)
      return createStringError(inconvertibleErrorCode(),
                               "invalid module symbol stream %u", index);
    if (current)
      output.push_back(std::move(*current).toJson());
  }
  return output;
}

Expected<json::Array> collectLines(InputFile &input, DbiStream &dbi) {
  struct LineGroup {
    std::string file;
    uint16_t section;
    json::Array pairs;
  };

  std::vector<LineGroup> groups;
  std::unordered_map<std::string, size_t> groupByKey;
  const DbiModuleList &modules = dbi.modules();
  for (uint32_t index = 0; index < modules.getModuleCount(); ++index) {
    SymbolGroup group(&input, index);
    if (!group.hasDebugStream())
      continue;
    for (const DebugSubsectionRecord &subsection :
         group.getDebugSubsections()) {
      if (subsection.kind() != DebugSubsectionKind::Lines)
        continue;
      DebugLinesSubsectionRef lines;
      BinaryStreamReader reader(subsection.getRecordData());
      if (Error error = lines.initialize(reader))
        return std::move(error);
      uint16_t section = lines.header()->RelocSegment;
      uint32_t base = lines.header()->RelocOffset;
      for (const LineColumnEntry &block : lines) {
        Expected<StringRef> file = group.getNameFromChecksums(block.NameIndex);
        if (!file)
          return file.takeError();
        std::string key = file->str();
        key.push_back('\0');
        key += std::to_string(section);
        auto [position, inserted] = groupByKey.try_emplace(key, groups.size());
        if (inserted)
          groups.push_back(LineGroup{file->str(), section, {}});
        json::Array &pairs = groups[position->second].pairs;
        for (const LineNumberEntry &line : block.LineNumbers) {
          LineInfo info(line.Flags);
          pairs.push_back(
              json::Array{info.getStartLine(), base + uint32_t(line.Offset)});
        }
      }
    }
  }
  json::Array output;
  for (LineGroup &group : groups)
    output.push_back(json::Object{{"file", std::move(group.file)},
                                  {"section", group.section},
                                  {"pairs", std::move(group.pairs)}});
  return output;
}

Expected<json::Array> collectLabels(InputFile &input, DbiStream &dbi) {
  json::Array output;
  const DbiModuleList &modules = dbi.modules();
  for (uint32_t index = 0; index < modules.getModuleCount(); ++index) {
    SymbolGroup group(&input, index);
    if (!group.hasDebugStream())
      continue;
    bool hadError = false;
    for (CVSymbol symbol : group.getPdbModuleStream().symbols(&hadError)) {
      if (symbol.kind() != SymbolKind::S_LABEL32)
        continue;
      Expected<LabelSym> record = deserializeSymbol<LabelSym>(symbol);
      if (!record)
        return record.takeError();
      output.push_back(json::Object{
          {"type", "S_LABEL32"},
          {"section", record->Segment},
          {"offset", record->CodeOffset},
          {"flags", uint32_t(record->Flags)},
          {"name", jsonString(record->Name)},
      });
    }
    if (hadError)
      return createStringError(inconvertibleErrorCode(),
                               "invalid module symbol stream %u", index);
  }
  return output;
}

json::Array collectModules(DbiStream &dbi) {
  json::Array output;
  const DbiModuleList &modules = dbi.modules();
  for (uint32_t index = 0; index < modules.getModuleCount(); ++index) {
    DbiModuleDescriptor module = modules.getModuleDescriptor(index);
    StringRef moduleName = module.getModuleName();
    StringRef objectName = module.getObjFileName();
    json::Object item{
        {"id", index + 1},
        {"obj", jsonString(moduleName)},
        {"lib", nullptr},
    };
    if (moduleName != objectName)
      item["lib"] = jsonString(objectName);
    output.push_back(std::move(item));
  }
  return output;
}

Expected<json::Object> buildIndex(StringRef path, bool includeTypes) {
  std::unique_ptr<IPDBSession> baseSession;
  if (Error error = loadDataForPDB(PDB_ReaderType::Native, path, baseSession))
    return std::move(error);
  auto &session = static_cast<NativeSession &>(*baseSession);
  PDBFile &file = session.getPDBFile();
  InfoStream &info = cantFail(file.getPDBInfoStream());
  json::Array guidBytes;
  for (uint8_t byte : info.getGuid().Guid)
    guidBytes.push_back(byte);
  InputFile input(&file);
  DbiStream &dbi = cantFail(file.getPDBDbiStream());

  Expected<json::Array> publics = collectPublics(file);
  if (!publics)
    return publics.takeError();
  Expected<json::Array> globals = collectGlobals(file);
  if (!globals)
    return globals.takeError();
  Expected<json::Array> functions = collectFunctions(input, dbi);
  if (!functions)
    return functions.takeError();
  Expected<json::Array> lines = collectLines(input, dbi);
  if (!lines)
    return lines.takeError();
  Expected<json::Array> labels = collectLabels(input, dbi);
  if (!labels)
    return labels.takeError();

  ContributionCollector contributions;
  dbi.visitSectionContributions(contributions);

  json::Object output{
      {"guid_bytes", std::move(guidBytes)},
      {"age", info.getAge()},
      {"publics", std::move(*publics)},
      {"globals", std::move(*globals)},
      {"functions", std::move(*functions)},
      {"labels", std::move(*labels)},
      {"lines", std::move(*lines)},
      {"section_contributions", std::move(contributions.values)},
      {"modules", collectModules(dbi)},
  };

  if (includeTypes) {
    TpiStream &tpi = cantFail(file.getPDBTpiStream());
    Expected<json::Array> types = collectTypes(input, tpi);
    if (!types)
      return types.takeError();
    output["types"] = std::move(*types);
  }

  return output;
}

} // namespace

int main(int argc, char **argv) {
  bool includeTypes = true;
  StringRef path;
  if (argc == 2) {
    path = argv[1];
  } else if (argc == 3 && StringRef(argv[1]) == "--no-types") {
    includeTypes = false;
    path = argv[2];
  } else {
    errs() << "usage: native_pdb_index [--no-types] PDB\n";
    return 2;
  }

  ExitOnError exitOnError("native_pdb_index: ");
  json::Object index = exitOnError(buildIndex(path, includeTypes));
  outs() << formatv("{0}\n", json::Value(std::move(index)));
  return 0;
}
