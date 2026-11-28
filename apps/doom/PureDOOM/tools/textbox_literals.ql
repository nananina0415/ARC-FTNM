import cpp
import semmle.code.cpp.dataflow.new.DataFlow
import semmle.code.cpp.dataflow.new.TaintTracking
import semmle.code.cpp.rangeanalysis.SimpleRangeAnalysis

private predicate isOverwrittenCopy(StringLiteral literal) {
  // An append followed immediately by a full copy leaves only the final copy's text.
  exists(BlockStmt block, int index, FunctionCall first, FunctionCall append,
    FunctionCall overwrite, Variable buffer |
    first = block.getStmt(index).(ExprStmt).getExpr() and
    append = block.getStmt(index + 1).(ExprStmt).getExpr() and
    overwrite = block.getStmt(index + 2).(ExprStmt).getExpr() and
    first.getTarget().hasGlobalName("D_CopyText") and
    append.getTarget().hasGlobalName("D_AppendText") and
    overwrite.getTarget().hasGlobalName("D_CopyText") and
    first.getArgument(0).(VariableAccess).getTarget() = buffer and
    append.getArgument(0).(VariableAccess).getTarget() = buffer and
    overwrite.getArgument(0).(VariableAccess).getTarget() = buffer and
    not append.getArgument(2).getAChild*().(VariableAccess).getTarget() = buffer and
    overwrite.getArgument(2) instanceof StringLiteral and
    literal = first.getArgument(2)
  )
}

private predicate isUnreachableQuitMessage(StringLiteral literal) {
  exists(GlobalVariable messages, int index |
    messages.hasGlobalName("endmsg") and
    literal = messages.getInitializer().getExpr().(ArrayAggregateLiteral).getAnElementExpr(index) and
    forall(VariableAccess access | access.getTarget() = messages |
      exists(ArrayExpr use |
        use.getArrayBase() = access and
        upperBound(use.getArrayOffset().getFullyConverted()) < index
      )
    )
  )
}

private predicate isResourceOrSaveMetadata(StringLiteral literal) {
  literal.getEnclosingFunction().hasGlobalName("W_GetNumForName")
  or
  exists(FunctionCall copy |
    copy.getEnclosingFunction().hasGlobalName("G_DoSaveGame") and
    copy.getTarget().hasGlobalName("doom_strcpy") and
    copy.getArgument(0).(VariableAccess).getTarget().getName() = "name2" and
    literal = copy.getArgument(1)
  )
}

module TextBoxConfig implements DataFlow::ConfigSig {
  predicate isSource(DataFlow::Node source) {
    exists(StringLiteral literal |
      (source.asExpr() = literal or source.asIndirectExpr(1) = literal) and
      not isOverwrittenCopy(literal) and
      not isUnreachableQuitMessage(literal) and
      not isResourceOrSaveMetadata(literal)
    )
  }

  predicate isSink(DataFlow::Node sink) {
    exists(FieldAccess text |
      text.getTarget().getName() = "text" and
      text.getEnclosingFunction().hasGlobalName("V_PushTextRange") and
      (sink.asExpr() = text or sink.asIndirectExpr(1) = text)
    )
    or
    // HUD 메시지는 글자 단위로 복사하므로 원문 인자를 추적한다.
    exists(FunctionCall add, Expr text |
      add.getTarget().hasGlobalName("HUlib_addMessageToSText") and
      text = add.getArgument([1, 2]) and
      (sink.asExpr() = text or sink.asIndirectArgument(1) = text)
    )
  }

  predicate isAdditionalFlowStep(DataFlow::Node source, DataFlow::Node target) {
    exists(FunctionCall copy |
      copy.getTarget().hasGlobalName(["doom_memcpy", "doom_strcpy", "doom_concat"]) and
      source.asIndirectArgument(1) = copy.getArgument(1) and
      target.asDefiningArgument(1) = copy.getArgument(0)
    )
    or
    exists(FunctionCall copy |
      copy.getTarget().hasGlobalName(["D_CopyText", "D_AppendText", "D_CopyAscii", "D_AppendAscii"]) and
      source.asIndirectArgument(1) = copy.getArgument(2) and
      target.asDefiningArgument(1) = copy.getArgument(0)
    )
    or
    // Game logic writes the HUD message through aliases of the current player.
    exists(AssignExpr write, FieldAccess read, Field message |
      message.getName() = "message" and
      write.getLValue().(FieldAccess).getTarget() = message and
      read.getTarget() = message and
      read.getEnclosingFunction().hasGlobalName("HU_Ticker") and
      (
        source.asExpr() = write.getRValue() and target.asExpr() = read
        or
        source.asIndirectExpr(1) = write.getRValue() and target.asIndirectExpr(1) = read
      )
    )
    or
    // The save menu writes an empty-slot label into a row that other functions display.
    exists(FunctionCall copy, ArrayExpr slot, ArrayExpr row, GlobalVariable descriptions |
      descriptions.hasGlobalName("savegamestrings") and
      copy.getTarget().hasGlobalName("D_CopyText") and
      slot = copy.getArgument(0).(AddressOfExpr).getOperand().(ArrayExpr).getArrayBase() and
      slot.getArrayBase().(VariableAccess).getTarget() = descriptions and
      row.getArrayBase().(VariableAccess).getTarget() = descriptions and
      source.asIndirectArgument(1) = copy.getArgument(2) and target.asIndirectExpr(1) = row
    )
    or
    exists(FieldAccess read, ArrayExpr element, ClassAggregateLiteral item, Expr initializer |
      read.getQualifier() = element and
      item = element.getArrayBase().(VariableAccess).getTarget().getInitializer().getExpr()
        .(ArrayAggregateLiteral).getAnElementExpr(_) and
      initializer = item.getAFieldExpr(read.getTarget()) and
      source.asExpr() = initializer and target.asExpr() = read
    )
  }
}

module TextBoxFlow = TaintTracking::Global<TextBoxConfig>;

from StringLiteral literal, DataFlow::Node source, Location origin
where
  (source.asExpr() = literal or source.asIndirectExpr(1) = literal) and
  exists(DataFlow::Node sink | TextBoxFlow::flow(source, sink)) and
  origin = literal.findRootCause().getLocation()
select literal.getValue() as text, origin.getFile().getRelativePath() as file,
  origin.getStartLine() as line