// Copyright (c) 2002-2014 JavaMOP Team. All Rights Reserved.
package javamop.parser.ast.aspectj;

import javamop.parser.ast.visitor.GenericVisitor;
import javamop.parser.ast.visitor.VoidVisitor;

import java.util.List;

public class ResultPointCut extends PointCut {

    private final List<TypePattern> results;

    public ResultPointCut(int line, int column, String type, List<TypePattern> results){
        super(line, column, type);
        this.results = results;
    }

    public List<TypePattern> getResults() { return results; }

    @Override
    public <A> void accept(VoidVisitor<A> v, A arg) {
        v.visit(this, arg);
    }

    @Override
    public <R, A> R accept(GenericVisitor<R, A> v, A arg) {
        return v.visit(this, arg);
    }
}
