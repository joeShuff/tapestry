import re
class Sym(str):
    pass
def parse(text):
    tokens = re.findall(r'\(|\)|"(?:[^"\\]|\\.)*"|[^\s()"]+', text)
    stack=[[]]
    for t in tokens:
        if t=='(':
            stack.append([])
        elif t==')':
            x=stack.pop(); stack[-1].append(x)
        elif t.startswith('"'):
            stack[-1].append(t[1:-1].replace('\\"','"').replace('\\\\','\\'))
        else:
            stack[-1].append(Sym(t))
    return stack[0]
def dump(x, ind=0):
    if isinstance(x, list):
        if not x: return '()'
        simple = all(not isinstance(i, list) for i in x)
        if simple:
            return '(' + ' '.join(dump(i) for i in x) + ')'
        out='(' + ' '.join(dump(i) for i in x if not isinstance(i,list))
        # keep order: print sequentially
        parts=[]
        line='('
        first=True
        res='('
        items=[]
        for i in x:
            if isinstance(i,list):
                items.append('\n'+'  '*(ind+1)+dump(i,ind+1))
            else:
                items.append((' ' if items else '')+dump(i))
        return '('+''.join(items)+')'
    if isinstance(x, Sym): return str(x)
    if isinstance(x,(int,float)):
        return fmt(x)
    s=str(x).replace('\\','\\\\').replace('"','\\"')
    return '"'+s+'"'
def fmt(v):
    if isinstance(v,int): return str(v)
    s=('%.4f'%v).rstrip('0').rstrip('.')
    return '0' if s in ('-0','') else s
def find(x, key):
    return [i for i in x if isinstance(i,list) and i and i[0]==key]
