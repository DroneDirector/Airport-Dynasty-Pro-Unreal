# Unreal 5.7 ships an older ONNX Runtime whose GroupQueryAttention takes at most 9 inputs.
# The Chatterbox LM export has 11 (last two empty). This drops trailing empty inputs.
# Usage: python -P Tools/chatterbox_patch_gqa.py language_model_q4.onnx language_model_q4_ue.onnx
import onnx,sys,collections
src,dst=sys.argv[1],sys.argv[2]
m=onnx.load(src)
print('ir',m.ir_version,[(o.domain,o.version) for o in m.opset_import])
ops=collections.Counter((n.domain,n.op_type) for n in m.graph.node);print([k for k in ops if k[0]])
n_fix=0
for n in m.graph.node:
    if n.op_type=='GroupQueryAttention':
        ins=list(n.input)
        while len(ins)>9 and ins[-1]=='': ins.pop()
        if len(ins)!=len(n.input):
            del n.input[:]; n.input.extend(ins); n_fix+=1
        if len(ins)>9: print('still',len(ins),ins[9:])
print('fixed',n_fix)
onnx.save(m,dst)
