/* miao-code — MITNC-1.0, 纯整活. UTF-8 C11 tree-walk interpreter. */
#define _XOPEN_SOURCE 700
#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <math.h>
#include <stdbool.h>
#include <stdarg.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define VERSION "0.3.0"
#define SOURCE_LIMIT (4u * 1024u * 1024u)
#define MEMORY_LIMIT (128u * 1024u * 1024u)
#define DEPTH_LIMIT 128
#define STEP_LIMIT 10000000u

typedef struct Mem { struct Mem *next; size_t size; max_align_t align; } Mem;
static Mem *allocations;
static size_t allocated;
static void *mem(size_t n) {
    if (n > MEMORY_LIMIT || allocated > MEMORY_LIMIT - n) {
        fputs("哦内个内个 错误：猫窝超过 128 MiB 内存预算\n", stderr); exit(2);
    }
    Mem *m = calloc(1, sizeof(*m) + (n ? n : 1));
    if (!m) { fputs("哦内个内个 错误：猫粮不足（内存分配失败）\n", stderr); exit(2); }
    m->size = n; m->next = allocations; allocations = m; allocated += n;
    return m + 1;
}
static void cleanup(void) { while (allocations) { Mem *m=allocations; allocations=m->next; free(m); } }
static char *slice(const char *s,size_t n) { char *r=mem(n+1); memcpy(r,s,n); return r; }
static char *copy(const char *s) { return slice(s,strlen(s)); }
static void *grow(void *old,size_t n,size_t cap,size_t unit) {
    void *p=mem(cap*unit); if(n)memcpy(p,old,n*unit); return p;
}
typedef enum {
    END, ID, NUMBER, STRING, LP, RP, LB, RB, LS, RS, COMMA, SEMI, DOT, COLON,
    ADD, SUB, MUL, DIV, MOD, NOT, ASSIGN, EQ, NE, LT, LE, GT, GE, AND, OR, COALESCE, OPTIONAL_DOT, OPTIONAL_LS,
    ADDEQ, SUBEQ, MULEQ, DIVEQ, MODEQ, INC, DEC, ELLIPSIS
} TK;
typedef struct { TK k; char *s; const char *file; int line,col; bool integral,min_magnitude; int64_t i; double f; } Token;
static void diagnostic(Token t,bool warning,const char *fmt,...) {
    fprintf(stderr,"%s %s:%d:%d：",warning?"老吴 警告：":"哦内个内个 错误：",t.file?t.file:"<miao>",t.line,t.col);
    va_list ap; va_start(ap,fmt); vfprintf(stderr,fmt,ap); va_end(ap); fputc('\n',stderr);
}
typedef struct { const char *s,*file; size_t at,n; int line,col; Token *v;size_t count,cap;bool bad; } Lexer;
static bool start(Lexer*l,const char*s) { return strlen(s)<=l->n-l->at&&!memcmp(l->s+l->at,s,strlen(s)); }
static unsigned char peek(Lexer*l) { return l->at<l->n?(unsigned char)l->s[l->at]:0; }
static void advance(Lexer*l) { unsigned char c=peek(l); if(l->at<l->n){l->at++;if(c=='\n'){l->line++;l->col=1;}else if((c&0xc0)!=0x80)l->col++;} }
static bool utf8(const unsigned char*s,size_t n) {
    for(size_t i=0;i<n;) {
        unsigned c=s[i]; if(c<128){if(!c)return false;i++;continue;}
        int k=c>=0xc2&&c<=0xdf?2:c>=0xe0&&c<=0xef?3:c>=0xf0&&c<=0xf4?4:0;
        if(!k||i+(size_t)k>n)return false;
        for(int j=1;j<k;j++)if((s[i+(size_t)j]&0xc0)!=0x80)return false;
        if((c==0xe0&&s[i+1]<0xa0)||(c==0xed&&s[i+1]>=0xa0)||(c==0xf0&&s[i+1]<0x90)||(c==0xf4&&s[i+1]>=0x90))return false;
        i+=(size_t)k;
    } return true;
}
static void token_push(Lexer*l,Token t) {
    if(l->count==l->cap){size_t c=l->cap?l->cap*2:128;l->v=grow(l->v,l->count,c,sizeof(Token));l->cap=c;}
    l->v[l->count++]=t;
}
static bool idstart(unsigned char c) { return c>=128||isalpha(c)||c=='_'; }
static bool idmore(unsigned char c) { return idstart(c)||isdigit(c); }
static void lex(Lexer*l) {
    if(!utf8((const unsigned char*)l->s,l->n)){Token t={.file=l->file,.line=1,.col=1};diagnostic(t,false,"源文件必须是有效 UTF-8，且不能含 NUL");l->bad=true;return;}
    if(start(l,"\xef\xbb\xbf")){l->at=3;}
    while(l->at<l->n&&!l->bad) {
        if(isspace(peek(l))){advance(l);continue;}
        Token t={.file=l->file,.line=l->line,.col=l->col};size_t b=l->at;unsigned char c=peek(l);
        if(start(l,"//")||(b==0&&start(l,"#!"))){while(peek(l)&&peek(l)!='\n')advance(l);continue;}
        if(start(l,"/*")){advance(l);advance(l);int depth=1;while(peek(l)&&depth){if(start(l,"/*")){depth++;advance(l);advance(l);}else if(start(l,"*/")){depth--;advance(l);advance(l);}else advance(l);}if(depth){diagnostic(t,false,"块注释没有闭合");l->bad=true;}continue;}
        if(c=='"') {
            advance(l);char *s=mem(l->n-b+1);size_t n=0;
            while(peek(l)&&peek(l)!='"') {
                c=peek(l);advance(l);
                if(c=='\\'){c=peek(l);advance(l);switch(c){case 'n':s[n++]='\n';break;case 'r':s[n++]='\r';break;case 't':s[n++]='\t';break;case '"':s[n++]='"';break;case '\\':s[n++]='\\';break;default:diagnostic(t,false,"不支持的字符串转义（仅支持 \\n \\r \\t \\\" \\\\）");l->bad=true;break;}}
                else s[n++]=(char)c;
            }
            if(peek(l)!='"'){diagnostic(t,false,"字符串没有闭合");l->bad=true;break;}
            advance(l);t.k=STRING;t.s=s;token_push(l,t);continue;
        }
        if(isdigit(c)) {
            int base=10;
            if(start(l,"0x")||start(l,"0X")){base=16;advance(l);advance(l);b=l->at;while(isxdigit(peek(l)))advance(l);}
            else if(start(l,"0b")||start(l,"0B")){base=2;advance(l);advance(l);b=l->at;while(peek(l)=='0'||peek(l)=='1')advance(l);}
            else {while(isdigit(peek(l)))advance(l);if(peek(l)=='.'&&l->at+1<l->n&&isdigit((unsigned char)l->s[l->at+1])){advance(l);while(isdigit(peek(l)))advance(l);}
                if(peek(l)=='e'||peek(l)=='E'){advance(l);if(peek(l)=='+'||peek(l)=='-')advance(l);if(!isdigit(peek(l))){diagnostic(t,false,"指数后面需要数字");l->bad=true;}while(isdigit(peek(l)))advance(l);}}
            t.k=NUMBER;t.s=slice(l->s+b,l->at-b);t.integral=base!=10||(!strchr(t.s,'.')&&!strchr(t.s,'e')&&!strchr(t.s,'E'));
            errno=0;char *end=NULL;
            if(t.integral){
                t.i=strtoll(t.s,&end,base);
                if(errno==ERANGE&&base==10&&!strcmp(t.s,"9223372036854775808")){
                    t.min_magnitude=true;t.i=INT64_MIN;errno=0;
                }
            }else t.f=strtod(t.s,&end);
            if(!*t.s||errno==ERANGE||!end||*end||(!t.integral&&!isfinite(t.f))||idmore(peek(l))){diagnostic(t,false,"数字格式错误或超出范围");l->bad=true;}
            token_push(l,t);continue;
        }
        if(idstart(c)){advance(l);while(idmore(peek(l)))advance(l);t.k=ID;t.s=slice(l->s+b,l->at-b);token_push(l,t);continue;}
        struct Pair { const char*s;TK k; } pairs[]={{"==",EQ},{"!=",NE},{"<=",LE},{">=",GE},{"&&",AND},{"||",OR},{"??",COALESCE},{"?.",OPTIONAL_DOT},{"?[",OPTIONAL_LS},{"+=",ADDEQ},{"-=",SUBEQ},{"*=",MULEQ},{"/=",DIVEQ},{"%=",MODEQ},{"++",INC},{"--",DEC}};
        bool paired=false;if(start(l,"...")){t.k=ELLIPSIS;advance(l);advance(l);advance(l);paired=true;}else for(size_t i=0;i<sizeof pairs/sizeof*pairs;i++)if(start(l,pairs[i].s)){t.k=pairs[i].k;advance(l);advance(l);paired=true;break;}
        if(!paired){advance(l);switch(c){case '(':t.k=LP;break;case ')':t.k=RP;break;case '{':t.k=LB;break;case '}':t.k=RB;break;case '[':t.k=LS;break;case ']':t.k=RS;break;case ',':t.k=COMMA;break;case ';':t.k=SEMI;break;case '.':t.k=DOT;break;case ':':t.k=COLON;break;case '+':t.k=ADD;break;case '-':t.k=SUB;break;case '*':t.k=MUL;break;case '/':t.k=DIV;break;case '%':t.k=MOD;break;case '!':t.k=NOT;break;case '=':t.k=ASSIGN;break;case '<':t.k=LT;break;case '>':t.k=GT;break;default:diagnostic(t,false,"无法识别字符 0x%02x（标点请用半角）",c);l->bad=true;break;}}
        t.s=slice(l->s+b,l->at-b);token_push(l,t);
    }
    Token end={.k=END,.s="",.file=l->file,.line=l->line,.col=l->col};token_push(l,end);
}
typedef enum { ANY_T,INT_T,FLOAT_T,STR_T,BOOL_T,ARRAY_T,MAP_T,FUNC_T,CLASS_T,INSTANCE_T,RANGE_T,NULL_T } TypeTag;
typedef struct {TypeTag tag,elem;} Type;
typedef struct Expr Expr;typedef struct Stmt Stmt;
typedef enum { LITERAL,VAR,ARRAY,MAP,UNARY,BINARY,SET,CALL,INDEX,GET,LAMBDA,POSTFIX,CACHED } EK;
typedef struct {char*name;Type type;Token t;Expr*default_value;bool variadic;} Param;
typedef enum { P_LITERAL,P_WILD,P_BIND,P_ARRAY } PatternKind;
typedef struct Pattern Pattern;typedef struct MatchCase MatchCase;
struct Pattern {PatternKind k;Token t;Type type;char*name;Expr*value;Pattern**items;size_t n,cap;};
struct MatchCase {Pattern*pattern;Expr*guard;Stmt*body;MatchCase*next;Token t;};
struct Expr {void *cached;EK k;Token t;Expr *a,*b;Expr **items;char **arg_names;size_t n,cap;Param *params;size_t np;Stmt*body;Type type;bool optional;};
typedef enum { BLOCK,PRINT,DECL,FUN,RETURN,IF,WHILE,FOR,EACH,BREAK,CONTINUE,EXPR,THROW,TRY,IMPORT,CLASS,ENUM,MATCH } SK;
struct Stmt {SK k;Token t;Stmt*next,*body,*other,*last,*init;Expr*e,*cond,*step;char*name,*name2;Type type;Param*params;size_t np;bool fixed;int repeat;MatchCase*cases;};
typedef struct {Token*v;size_t at;bool bad;int depth,loops,functions;} Parser;
static Token *current(Parser*p){return &p->v[p->at];}
static bool word(Parser*p,const char*s){return current(p)->k==ID&&!strcmp(current(p)->s,s);}
static bool eat(Parser*p,TK k){if(current(p)->k==k){p->at++;return true;}return false;}
static bool takeword(Parser*p,const char*s){if(word(p,s)){p->at++;return true;}return false;}
static void perr(Parser*p,const char*msg){if(!p->bad){diagnostic(*current(p),false,"%s，实际看到“%s”",msg,current(p)->s);p->bad=true;}}
static void expect(Parser*p,TK k,const char*s){if(!eat(p,k))perr(p,s);}
static bool builtin_name(const char*s){static const char*names[]={"长度","加入","吸猫","键们","值们","有无","删掉","类型名","区间","映射","筛选","折叠","任一","全都","排序","切片"};for(size_t i=0;i<sizeof names/sizeof*names;i++)if(!strcmp(s,names[i]))return true;return false;}
static bool reserved_name(const char*s){static const char*names[]={"真","假","空"};if(builtin_name(s))return true;for(size_t i=0;i<sizeof names/sizeof*names;i++)if(!strcmp(s,names[i]))return true;return false;}
static char *identifier(Parser*p){if(current(p)->k!=ID){perr(p,"这里需要名字");return "";}char*s=p->v[p->at++].s;if(reserved_name(s))perr(p,"这个名字是猫语字面量或内建函数，不能重新声明");return s;}
static Expr *enew(EK k,Token t){Expr*e=mem(sizeof*e);e->k=k;e->t=t;return e;}
static Stmt *snew(SK k,Token t){Stmt*s=mem(sizeof*s);s->k=k;s->t=t;return s;}
static void eappend(Expr*e,Expr*x){if(e->n==e->cap){size_t c=e->cap?e->cap*2:8;e->items=grow(e->items,e->n,c,sizeof(Expr*));e->cap=c;}e->items[e->n++]=x;}
static void call_append(Expr*e,Expr*x,char*name){if(e->n==e->cap){size_t c=e->cap?e->cap*2:8;e->items=grow(e->items,e->n,c,sizeof(Expr*));e->arg_names=grow(e->arg_names,e->n,c,sizeof(char*));e->cap=c;}e->items[e->n]=x;e->arg_names[e->n]=name;e->n++;}
static TypeTag named_type(const char*s){if(!strcmp(s,"吕布"))return INT_T;if(!strcmp(s,"刀哥")||!strcmp(s,"典韦"))return FLOAT_T;if(!strcmp(s,"老六")||!strcmp(s,"曹操"))return BOOL_T;if(!strcmp(s,"老吴")||!strcmp(s,"貂蝉"))return STR_T;if(!strcmp(s,"猫窝"))return ARRAY_T;if(!strcmp(s,"猫谱"))return MAP_T;if(!strcmp(s,"猫步"))return RANGE_T;if(!strcmp(s,"耄耋"))return ANY_T;return NULL_T;}
static bool is_type(Parser*p){return current(p)->k==ID&&named_type(current(p)->s)!=NULL_T;}
static Type parse_type(Parser*p){Type t={ANY_T,ANY_T};if(!is_type(p)){perr(p,"这里需要类型：吕布、刀哥、老吴、老六、耄耋、猫窝或猫谱");return t;}t.tag=named_type(identifier(p));if(eat(p,LS)){expect(p,RS,"数组类型缺少 ]");t.elem=t.tag;t.tag=ARRAY_T;}return t;}
static Expr *expression(Parser*p);
static Stmt *statement(Parser*p);
static Pattern *parse_pattern(Parser*p);
static Pattern *pnew(PatternKind k,Token t){Pattern*p=mem(sizeof*p);p->k=k;p->t=t;p->type=(Type){ANY_T,ANY_T};return p;}
static void pattern_append(Pattern*p,Pattern*x){if(p->n==p->cap){size_t c=p->cap?p->cap*2:4;p->items=grow(p->items,p->n,c,sizeof(Pattern*));p->cap=c;}p->items[p->n++]=x;}
static Pattern *pattern_inner(Parser*p){
    Token t=*current(p);
    if(eat(p,LS)){Pattern*out=pnew(P_ARRAY,t);if(!eat(p,RS)){do{pattern_append(out,parse_pattern(p));}while(eat(p,COMMA)&&current(p)->k!=RS&&!p->bad);expect(p,RS,"数组模式缺少 ]");}return out;}
    if(eat(p,SUB)){Token num=*current(p);if(!eat(p,NUMBER)){perr(p,"负数模式需要数字");return pnew(P_WILD,t);}if(num.integral){num.i=num.min_magnitude?INT64_MIN:-num.i;num.min_magnitude=false;}else num.f=-num.f;Pattern*out=pnew(P_LITERAL,t);out->value=enew(LITERAL,num);return out;}
    if(current(p)->k==NUMBER||current(p)->k==STRING||word(p,"真")||word(p,"假")||word(p,"空")){p->at++;if(t.min_magnitude)perr(p,"模式中的正整数超出范围");Pattern*out=pnew(P_LITERAL,t);out->value=enew(LITERAL,t);return out;}
    if(current(p)->k==ID){
        p->at++;
        if(!strcmp(t.s,"_"))return pnew(P_WILD,t);
        if(named_type(t.s)!=NULL_T){p->at--;Pattern*out=pnew(P_BIND,t);out->type=parse_type(p);out->name=identifier(p);return out;}
        if(reserved_name(t.s))perr(p,"模式不能绑定内建名字");
        Pattern*out=pnew(P_BIND,t);out->type=(Type){ANY_T,ANY_T};out->name=t.s;return out;
    }
    perr(p,"当后面需要常量、_、类型绑定或数组模式");return pnew(P_WILD,t);
}
static Pattern *parse_pattern(Parser*p){if(++p->depth>DEPTH_LIMIT){perr(p,"模式嵌套超过 128 层");p->depth--;return pnew(P_WILD,*current(p));}Pattern*out=pattern_inner(p);p->depth--;return out;}
static Stmt *block(Parser*p) {
    Token t=*current(p);Stmt*s=snew(BLOCK,t);expect(p,LB,"代码块需要 {");
    if(++p->depth>DEPTH_LIMIT){perr(p,"语法嵌套超过 128 层");p->depth--;return s;}
    Stmt**tail=&s->body;while(current(p)->k!=END&&current(p)->k!=RB&&!p->bad){Stmt*x=statement(p);*tail=x;tail=&x->next;}expect(p,RB,"代码块缺少 }");p->depth--;return s;
}
static Param *parameters(Parser*p,size_t*n) {
    Param*v=NULL;size_t cap=0;bool saw_default=false,saw_variadic=false;expect(p,LP,"函数参数需要 (");
    if(!eat(p,RP)){do{
        if(*n==cap){size_t c=cap?cap*2:4;v=grow(v,*n,c,sizeof(Param));cap=c;}
        Param q={.t=*current(p),.type={ANY_T,ANY_T}};
        if(eat(p,ELLIPSIS))q.variadic=true;
        if(is_type(p))q.type=parse_type(p);
        if(eat(p,ELLIPSIS))q.variadic=true;
        q.name=identifier(p);
        if(eat(p,ASSIGN)){q.default_value=expression(p);saw_default=true;}
        if(q.variadic){if(saw_variadic)perr(p,"一个哈基米只能有一个可变参数");if(q.default_value)perr(p,"可变参数不能设置默认值");saw_variadic=true;}
        else if(saw_variadic)perr(p,"可变参数必须是最后一个参数");
        else if(saw_default&&!q.default_value)perr(p,"带默认值的参数必须放在必填参数后面");
        for(size_t i=0;i<*n;i++)if(!strcmp(v[i].name,q.name))perr(p,"参数名重复");
        v[(*n)++]=q;
    }while(eat(p,COMMA)&&!p->bad);expect(p,RP,"函数参数缺少 )");}return v;
}
static Stmt *function_body(Parser*p) {int loops=p->loops;p->loops=0;p->functions++;Stmt*b=block(p);p->functions--;p->loops=loops;return b;}
static Expr *primary(Parser*p) {
    Token t=*current(p);
    if(eat(p,NUMBER)||eat(p,STRING)||takeword(p,"真")||takeword(p,"假")||takeword(p,"空"))return enew(LITERAL,t);
    if(takeword(p,"哈基米")){Expr*e=enew(LAMBDA,t);e->type=(Type){ANY_T,ANY_T};if(is_type(p))e->type=parse_type(p);e->params=parameters(p,&e->np);e->body=function_body(p);return e;}
    if(eat(p,ID))return enew(VAR,t);
    if(eat(p,LP)){Expr*e=expression(p);expect(p,RP,"表达式缺少 )");return e;}
    if(eat(p,LS)){Expr*e=enew(ARRAY,t);if(!eat(p,RS)){do{eappend(e,expression(p));}while(eat(p,COMMA)&&current(p)->k!=RS&&!p->bad);expect(p,RS,"数组缺少 ]");}return e;}
    if(eat(p,LB)){Expr*e=enew(MAP,t);if(!eat(p,RB)){do{Token key=*current(p);if(key.k!=STRING&&key.k!=ID){perr(p,"字典键必须是字符串或名字");break;}p->at++;key.k=STRING;eappend(e,enew(LITERAL,key));expect(p,COLON,"字典键后面需要 :");eappend(e,expression(p));}while(eat(p,COMMA)&&current(p)->k!=RB&&!p->bad);expect(p,RB,"字典缺少 }");}return e;}
    perr(p,"这里需要表达式");return enew(LITERAL,(Token){.k=ID,.s="空",.file=t.file,.line=t.line,.col=t.col});
}
static Expr *postfix(Parser*p) {
    Expr*e=primary(p);
    while(!p->bad){Token t=*current(p);
        if(eat(p,LP)){Expr*c=enew(CALL,t);c->a=e;bool saw_named=false;if(!eat(p,RP)){do{char*arg_name=NULL;if(current(p)->k==ID&&p->v[p->at+1].k==COLON){arg_name=current(p)->s;p->at++;eat(p,COLON);saw_named=true;}else if(saw_named){perr(p,"命名参数后不能再放位置参数");break;}Expr*arg=expression(p);call_append(c,arg,arg_name);}while(eat(p,COMMA)&&!p->bad);expect(p,RP,"调用缺少 )");}e=c;}
        else if(eat(p,LS)||eat(p,OPTIONAL_LS)){Expr*x=enew(INDEX,t);x->a=e;x->optional=t.k==OPTIONAL_LS;x->b=expression(p);expect(p,RS,"下标缺少 ]");e=x;}
        else if(eat(p,DOT)||eat(p,OPTIONAL_DOT)){Expr*x=enew(GET,t);x->a=e;x->optional=t.k==OPTIONAL_DOT;x->t=*current(p);identifier(p);e=x;}
        else if(eat(p,INC)||eat(p,DEC)){Expr*x=enew(POSTFIX,t);x->a=e;e=x;break;}
        else break;
    }return e;
}
static Expr *unary(Parser*p) {
    if(++p->depth>DEPTH_LIMIT){perr(p,"表达式嵌套超过 128 层");p->depth--;return enew(LITERAL,*current(p));}
    Token t=*current(p);Expr*e;
    if(t.k==SUB&&p->at+1<((size_t)SIZE_MAX)&&p->v[p->at+1].k==NUMBER&&p->v[p->at+1].min_magnitude){p->at+=2;t.k=NUMBER;t.integral=true;t.i=INT64_MIN;t.min_magnitude=false;e=enew(LITERAL,t);}
    else if(eat(p,NOT)||eat(p,SUB)||eat(p,ADD)){if(t.k==ADD&&current(p)->k==NUMBER&&current(p)->min_magnitude){perr(p,"这个整数只能作为 -9223372036854775808 使用");}e=enew(UNARY,t);e->a=unary(p);}
    else if(current(p)->k==NUMBER&&current(p)->min_magnitude){perr(p,"这个整数只能作为 -9223372036854775808 使用");e=postfix(p);}
    else e=postfix(p);p->depth--;return e;
}
static int precedence(TK k){switch(k){case COALESCE:return 1;case OR:return 2;case AND:return 3;case EQ:case NE:return 4;case LT:case LE:case GT:case GE:return 5;case ADD:case SUB:return 6;case MUL:case DIV:case MOD:return 7;default:return 0;}}
static Expr *binary(Parser*p,int minimum) {if(++p->depth>DEPTH_LIMIT){perr(p,"表达式嵌套超过 128 层");p->depth--;return enew(LITERAL,*current(p));}Expr*e=unary(p);while(!p->bad&&precedence(current(p)->k)>=minimum){Token t=p->v[p->at++];Expr*x=enew(BINARY,t);x->a=e;x->b=binary(p,precedence(t.k)+(t.k==COALESCE?0:1));e=x;}p->depth--;return e;}
static bool optional_target(Expr*e){return e&&(e->k==GET||e->k==INDEX)&&(e->optional||optional_target(e->a));}
static Expr *expression(Parser*p) {
    if(++p->depth>DEPTH_LIMIT){perr(p,"表达式嵌套超过 128 层");p->depth--;return enew(LITERAL,*current(p));}
    Expr*e=binary(p,1);TK k=current(p)->k;
    if(k==ASSIGN||k==ADDEQ||k==SUBEQ||k==MULEQ||k==DIVEQ||k==MODEQ){if(optional_target(e))perr(p,"空值安全访问不能作为赋值目标");Token t=p->v[p->at++];Expr*x=enew(SET,t);x->a=e;x->b=expression(p);e=x;}
    p->depth--;return e;
}
static Stmt *declaration(Parser*p,bool semicolon) {
    Token t=*current(p);Stmt*s=snew(DECL,t);s->fixed=takeword(p,"封印");s->type=parse_type(p);s->name=identifier(p);
    if(eat(p,ASSIGN))s->e=expression(p);else if(s->fixed)perr(p,"封印常量必须初始化");if(semicolon)expect(p,SEMI,"声明缺少分号 ;");return s;
}
static int meows(const char*s){int n=0;while(!strncmp(s,"喵",3)){n++;s+=3;}return *s?0:n;}
static Stmt *statement(Parser*p) {
    Token t=*current(p);
    if(t.k==LB)return block(p);
    int n=t.k==ID?meows(t.s):0;
    if(n){p->at++;Stmt*s=snew(PRINT,t);s->repeat=n;if(n>9)perr(p,"一次最多叫九声喵");
        Expr*args=enew(ARRAY,t);
        if(eat(p,LP)){if(!eat(p,RP)){do{eappend(args,expression(p));}while(eat(p,COMMA)&&!p->bad);expect(p,RP,"喵叫缺少 )");}}
        else eappend(args,expression(p));
        s->e=args;expect(p,SEMI,"喵叫缺少分号 ;");return s;}
    if(is_type(p)||word(p,"封印"))return declaration(p,true);
    if(takeword(p,"哈基米")){Stmt*s=snew(FUN,t);s->type=(Type){ANY_T,ANY_T};if(is_type(p))s->type=parse_type(p);s->name=identifier(p);s->params=parameters(p,&s->np);s->body=function_body(p);return s;}
    if(takeword(p,"回窝")){Stmt*s=snew(RETURN,t);if(!p->functions)perr(p,"回窝只能在函数里面");if(current(p)->k!=SEMI)s->e=expression(p);expect(p,SEMI,"回窝缺少分号 ;");return s;}
    if(takeword(p,"围观")){Stmt*s=snew(IF,t);expect(p,LP,"围观需要 (");s->cond=expression(p);expect(p,RP,"条件缺少 )");s->body=block(p);if(takeword(p,"否则")){if(word(p,"围观")){if(++p->depth>DEPTH_LIMIT){perr(p,"条件嵌套超过 128 层");p->depth--;}else{s->other=statement(p);p->depth--;}}else s->other=block(p);}return s;}
    if(takeword(p,"哈气")){Stmt*s=snew(WHILE,t);expect(p,LP,"哈气需要 (");s->cond=expression(p);expect(p,RP,"条件缺少 )");p->loops++;s->body=block(p);p->loops--;return s;}
    if(takeword(p,"巡逻")){Stmt*s=snew(FOR,t);expect(p,LP,"巡逻需要 (");if(current(p)->k!=SEMI){if(is_type(p)||word(p,"封印"))s->init=declaration(p,false);else{s->init=snew(EXPR,*current(p));s->init->e=expression(p);}}expect(p,SEMI,"巡逻初始化缺少 ;");if(current(p)->k!=SEMI)s->cond=expression(p);expect(p,SEMI,"巡逻条件缺少 ;");if(current(p)->k!=RP)s->step=expression(p);expect(p,RP,"巡逻缺少 )");p->loops++;s->body=block(p);p->loops--;return s;}
    if(takeword(p,"逐只")){Stmt*s=snew(EACH,t);expect(p,LP,"逐只需要 (");s->name=identifier(p);if(!takeword(p,"在"))perr(p,"逐只需要 在");s->e=expression(p);expect(p,RP,"逐只缺少 )");p->loops++;s->body=block(p);p->loops--;return s;}
    if(takeword(p,"溜了")||takeword(p,"嚼口香糖")){Stmt*s=snew(!strcmp(t.s,"溜了")?BREAK:CONTINUE,t);if(!p->loops)perr(p,"溜了/嚼口香糖只能出现在循环里面");expect(p,SEMI,"循环控制缺少 ;");return s;}
    if(takeword(p,"炸毛")){Stmt*s=snew(THROW,t);s->e=expression(p);expect(p,SEMI,"炸毛缺少 ;");return s;}
    if(takeword(p,"试试")){Stmt*s=snew(TRY,t);s->body=block(p);if(takeword(p,"接住")){expect(p,LP,"接住需要 (");s->name=identifier(p);expect(p,RP,"接住缺少 )");s->other=block(p);}if(takeword(p,"最后"))s->last=block(p);if(!s->other&&!s->last)perr(p,"试试后面至少需要 接住 或 最后");return s;}
    if(takeword(p,"串门")){Stmt*s=snew(IMPORT,t);if(current(p)->k!=STRING)perr(p,"串门需要字符串文件路径");else s->name=p->v[p->at++].s;if(takeword(p,"叫做"))s->name2=identifier(p);expect(p,SEMI,"串门缺少 ;");return s;}
    if(takeword(p,"猫咖")){Stmt*s=snew(CLASS,t);s->name=identifier(p);if(takeword(p,"继承"))s->name2=identifier(p);expect(p,LB,"猫咖需要 {");Stmt**tail=&s->body;while(current(p)->k!=RB&&current(p)->k!=END&&!p->bad){if(!word(p,"哈基米")){perr(p,"猫咖里面只能声明哈基米方法");break;}Stmt*m=statement(p);*tail=m;tail=&m->next;}expect(p,RB,"猫咖缺少 }");return s;}
    if(takeword(p,"对暗号")||takeword(p,"看看")){
        Stmt*s=snew(MATCH,t);expect(p,LP,"对暗号需要 (");s->e=expression(p);expect(p,RP,"对暗号缺少 )");expect(p,LB,"对暗号需要 {");
        MatchCase**tail=&s->cases;
        while(current(p)->k!=RB&&current(p)->k!=END&&!p->bad){
            if(takeword(p,"否则")){s->other=block(p);if(current(p)->k!=RB)perr(p,"否则必须放在暗号最后");break;}
            if(!takeword(p,"当")){perr(p,"暗号分支需要 当 或 否则");break;}
            MatchCase*c=mem(sizeof* c);c->t=*current(p);c->pattern=parse_pattern(p);
            if(takeword(p,"守卫")){expect(p,LP,"守卫需要 (");c->guard=expression(p);expect(p,RP,"守卫缺少 )");}
            c->body=block(p);*tail=c;tail=&c->next;
        }
        expect(p,RB,"对暗号缺少 }");return s;
    }
    if(takeword(p,"猫籍")){Stmt*s=snew(ENUM,t);s->name=identifier(p);expect(p,LB,"猫籍需要 {");Expr*items=enew(MAP,t);if(!eat(p,RB)){do{Token q=*current(p);identifier(p);q.k=STRING;eappend(items,enew(LITERAL,q));eappend(items,eat(p,ASSIGN)?expression(p):NULL);}while(eat(p,COMMA)&&current(p)->k!=RB&&!p->bad);expect(p,RB,"猫籍缺少 }");}s->e=items;eat(p,SEMI);return s;}
    Stmt*s=snew(EXPR,t);s->e=expression(p);expect(p,SEMI,"语句缺少分号 ;");return s;
}
static Stmt *program(Parser*p){Stmt*root=snew(BLOCK,*current(p)),**tail=&root->body;while(current(p)->k!=END&&!p->bad){Stmt*s=statement(p);*tail=s;tail=&s->next;}return root;}


typedef struct Env Env; typedef struct Function Function; typedef struct Map Map; typedef struct CatClass CatClass; typedef struct Instance Instance; typedef struct Module Module;
typedef enum { V_NULL,V_INT,V_FLOAT,V_BOOL,V_STRING,V_ARRAY,V_MAP,V_FUNC,V_NATIVE,V_CLASS,V_INSTANCE,V_RANGE } VK;
typedef struct Value Value;
typedef struct {int64_t start,stop,step;uint64_t n;} Range;
typedef struct { Value *v; size_t n,cap; TypeTag elem; } Array;
struct Map { char **keys; Value *values; size_t n,cap; };
struct Value { VK k; union { int64_t i; double f; bool b; char *s; Array *a; Map *m; Function *fn; CatClass *cls; Instance *obj; Range *range; } as; };
struct CatClass { char *name; CatClass *base; Stmt *methods; Env *closure; };
struct Instance { CatClass *cls; Map *fields; };
struct Module { char *path; bool loading; Value exports; Module *next; };
typedef struct Binding { char *name; Type type; Value v; bool fixed; struct Binding *next; } Binding;
struct Env { Env *parent; Binding *head; };
struct Function { char *name; Param *params; size_t n; size_t required; bool variadic; Type result; Stmt *body; Env *closure; };
typedef enum { NORMAL,RETURNED,BROKEN,CONTINUED,THROWN,FAILED } Flow;
typedef struct { Flow flow; Value v; } Outcome;
typedef struct { const char *file; unsigned steps; int calls; bool failed,throwing; int eval_depth; char *error; Value thrown; char *printbuf; Module *modules; } Runtime;
static Value vn(void){return (Value){.k=V_NULL};}
static Value vi(int64_t x){Value v={.k=V_INT};v.as.i=x;return v;}
static Value vf(double x){Value v={.k=V_FLOAT};v.as.f=x;return v;}
static Value vb(bool x){Value v={.k=V_BOOL};v.as.b=x;return v;}
static Value vs(const char*x){Value v={.k=V_STRING};v.as.s=copy(x?x:"");return v;}
static Value va(TypeTag elem){Value v={.k=V_ARRAY};v.as.a=mem(sizeof(Array));v.as.a->elem=elem;return v;}
static Value vm(void){Value v={.k=V_MAP};v.as.m=mem(sizeof(Map));return v;}
static Value vrange(int64_t start,int64_t stop,int64_t step){Value v={.k=V_RANGE};v.as.range=mem(sizeof(Range));v.as.range->start=start;v.as.range->stop=stop;v.as.range->step=step;__int128 d=(__int128)stop-(__int128)start,st=step; if((st>0&&d<=0)||(st<0&&d>=0))v.as.range->n=0;else{__int128 ad=d<0?-d:d,ast=st<0?-st:st,c=(ad+ast-1)/ast;v.as.range->n=c>(__int128)UINT64_MAX?UINT64_MAX:(uint64_t)c;}return v;}
static Env *env_new(Env*p){Env*e=mem(sizeof(Env));e->parent=p;return e;}
static Binding *lookup(Env*e,const char*n){for(;e;e=e->parent)for(Binding*b=e->head;b;b=b->next)if(!strcmp(b->name,n))return b;return NULL;}
static bool local_has(Env*e,const char*n){for(Binding*b=e->head;b;b=b->next)if(!strcmp(b->name,n))return true;return false;}
static const char *type_name(TypeTag t){switch(t){case INT_T:return "吕布";case FLOAT_T:return "刀哥";case STR_T:return "老吴";case BOOL_T:return "老六";case ARRAY_T:return "猫窝";case MAP_T:return "猫谱";case FUNC_T:return "哈基米";case INSTANCE_T:return "猫猫实例";case RANGE_T:return "猫步";case CLASS_T:return "猫咖";default:return "耄耋";}}
static TypeTag value_tag(Value v){switch(v.k){case V_INT:return INT_T;case V_FLOAT:return FLOAT_T;case V_BOOL:return BOOL_T;case V_STRING:return STR_T;case V_ARRAY:return ARRAY_T;case V_MAP:return MAP_T;case V_RANGE:return RANGE_T;case V_CLASS:return CLASS_T;case V_INSTANCE:return INSTANCE_T;case V_FUNC:case V_NATIVE:return FUNC_T;default:return ANY_T;}}
static bool type_ok(Type t,Value v){if(t.tag==ANY_T)return true;if(t.tag==FLOAT_T&&v.k==V_INT)return true;if(t.tag!=value_tag(v))return false;if(t.tag==ARRAY_T&&t.elem!=ANY_T){if(v.as.a->elem!=ANY_T&&v.as.a->elem!=t.elem)return false;for(size_t i=0;i<v.as.a->n;i++)if(value_tag(v.as.a->v[i])!=t.elem&&!(t.elem==FLOAT_T&&v.as.a->v[i].k==V_INT))return false;}return true;}
static void constrain(Type t,Value v){if(t.tag==ARRAY_T&&t.elem!=ANY_T&&v.k==V_ARRAY){v.as.a->elem=t.elem;if(t.elem==FLOAT_T)for(size_t i=0;i<v.as.a->n;i++)if(v.as.a->v[i].k==V_INT)v.as.a->v[i]=vf((double)v.as.a->v[i].as.i);}}

static Value default_value(Type t){switch(t.tag){case INT_T:return vi(0);case FLOAT_T:return vf(0);case BOOL_T:return vb(false);case STR_T:return vs("");case ARRAY_T:return va(t.elem);case MAP_T:return vm();default:return vn();}}
static bool value_text(Value v,char*out,size_t n,int depth);
static bool value_text(Value v,char*out,size_t cap,int depth){if(!cap)return false;int z=0;switch(v.k){case V_RANGE:z=snprintf(out,cap,"<猫步 %" PRId64 ":%" PRId64 ":%" PRId64 ">",v.as.range->start,v.as.range->stop,v.as.range->step);break;case V_NULL:z=snprintf(out,cap,"空");break;case V_BOOL:z=snprintf(out,cap,"%s",v.as.b?"真":"假");break;case V_INT:z=snprintf(out,cap,"%" PRId64,v.as.i);break;case V_FLOAT:z=snprintf(out,cap,"%.15g",v.as.f);break;case V_STRING:z=snprintf(out,cap,"%s",v.as.s);break;case V_FUNC:z=snprintf(out,cap,"<哈基米 %s>",v.as.fn->name);break;case V_NATIVE:z=snprintf(out,cap,"<猫猫内建函数>");break;case V_CLASS:z=snprintf(out,cap,"<猫咖 %s>",v.as.cls->name);break;case V_INSTANCE:z=snprintf(out,cap,"<%s 的猫>",v.as.obj->cls->name);break;case V_ARRAY:case V_MAP:{if(depth>16){z=snprintf(out,cap,"…");break;}size_t used=0;out[used++]=v.k==V_ARRAY?'[':'{';size_t count=v.k==V_ARRAY?v.as.a->n:v.as.m->n;for(size_t i=0;i<count;i++){if(used+8>=cap)return false;if(i){out[used++]=',';out[used++]=' ';}if(v.k==V_MAP){int q=snprintf(out+used,cap-used,"%s: ",v.as.m->keys[i]);if(q<0||(size_t)q>=cap-used)return false;used+=(size_t)q;}size_t before=used;if(!value_text(v.k==V_ARRAY?v.as.a->v[i]:v.as.m->values[i],out+used,cap-used,depth+1))return false;used+=strlen(out+before);}if(used+2>cap)return false;out[used++]=v.k==V_ARRAY?']':'}';out[used]=0;return true;}}return z>=0&&(size_t)z<cap;}
static void fail_at(Runtime*r,Token t,const char*fmt,...){if(r->failed||r->throwing)return;char msg[512];va_list ap;va_start(ap,fmt);vsnprintf(msg,sizeof msg,fmt,ap);va_end(ap);diagnostic(t,false,"%s",msg);r->failed=true;r->error=copy(msg);}
static bool truthy(Value v){switch(v.k){case V_RANGE:return v.as.range->n!=0;case V_NULL:return false;case V_BOOL:return v.as.b;case V_INT:return v.as.i!=0;case V_FLOAT:return v.as.f!=0;case V_STRING:return *v.as.s!=0;case V_ARRAY:return v.as.a->n!=0;case V_MAP:return v.as.m->n!=0;default:return true;}}
static bool numeric(Value v){return v.k==V_INT||v.k==V_FLOAT;}
static double number(Value v){return v.k==V_INT?(double)v.as.i:v.as.f;}
static bool same(Value a,Value b){if(a.k==V_INT&&b.k==V_INT)return a.as.i==b.as.i;if(numeric(a)&&numeric(b))return number(a)==number(b);if(a.k!=b.k)return false;switch(a.k){case V_NULL:return true;case V_BOOL:return a.as.b==b.as.b;case V_STRING:return !strcmp(a.as.s,b.as.s);case V_RANGE:return a.as.range==b.as.range;case V_ARRAY:return a.as.a==b.as.a;case V_MAP:return a.as.m==b.as.m;case V_FUNC:return a.as.fn==b.as.fn;case V_CLASS:return a.as.cls==b.as.cls;case V_INSTANCE:return a.as.obj==b.as.obj;case V_NATIVE:return !strcmp(a.as.s,b.as.s);default:return false;}}

static bool map_set(Map*m,const char*k,Value v){for(size_t i=0;i<m->n;i++)if(!strcmp(m->keys[i],k)){m->values[i]=v;return true;}if(m->n==m->cap){size_t c=m->cap?m->cap*2:8;m->keys=grow(m->keys,m->n,c,sizeof(char*));m->values=grow(m->values,m->n,c,sizeof(Value));m->cap=c;}m->keys[m->n]=copy(k);m->values[m->n++]=v;return true;}
static Value map_get(Map*m,const char*k){for(size_t i=0;i<m->n;i++)if(!strcmp(m->keys[i],k))return m->values[i];return vn();}
static bool map_has(Map*m,const char*k){for(size_t i=0;i<m->n;i++)if(!strcmp(m->keys[i],k))return true;return false;}
static bool map_delete(Map*m,const char*k){for(size_t i=0;i<m->n;i++)if(!strcmp(m->keys[i],k)){m->n--;if(i<m->n){memmove(m->keys+i,m->keys+i+1,(m->n-i)*sizeof(char*));memmove(m->values+i,m->values+i+1,(m->n-i)*sizeof(Value));}return true;}return false;}
static bool define(Env*e,const char*n,Type t,Value v,bool fixed,Token at,Runtime*r){if(local_has(e,n)){fail_at(r,at,"同一层已经有猫叫“%s”了",n);return false;}for(Env*p=e->parent;p;p=p->parent)if(local_has(p,n)){diagnostic(at,true,"变量“%s”遮住了外层的猫",n);break;}if(!type_ok(t,v)){fail_at(r,at,"“%s”声明为%s，却收到%s",n,type_name(t.tag),type_name(value_tag(v)));return false;}constrain(t,v);if(t.tag==FLOAT_T&&v.k==V_INT)v=vf((double)v.as.i);Binding*b=mem(sizeof(Binding));b->name=copy(n);b->type=t;b->v=v;b->fixed=fixed;b->next=e->head;e->head=b;return true;}
static bool setval(Binding*b,Value v,Token t,Runtime*r){if(b->fixed){fail_at(r,t,"常量猫不能改名换粮");return false;}if(!type_ok(b->type,v)){fail_at(r,t,"变量需要%s，不能塞进%s",type_name(b->type.tag),type_name(value_tag(v)));return false;}constrain(b->type,v);if(b->type.tag==FLOAT_T&&v.k==V_INT)v=vf((double)v.as.i);b->v=v;return true;}
static Value eval(Expr*,Env*,Runtime*);static Outcome execute(Stmt*,Env*,Runtime*);static Value method(Value,const char*,Token,Runtime*);static Value import_module(const char*,Token,Runtime*);
static Value call_function(Function*,Value*,char**,size_t,Token,Runtime*);
static Value call_native(const char*,Value*,size_t,Token,Runtime*);
static bool pattern_match(Pattern*p,Value v,Env*env,Runtime*r){
    if(!p||r->failed||r->throwing)return false;
    switch(p->k){
    case P_WILD:return true;
    case P_LITERAL:return same(v,eval(p->value,env,r));
    case P_BIND:
        if(p->type.tag!=ANY_T&&!type_ok(p->type,v))return false;
        return define(env,p->name,p->type,v,false,p->t,r);
    case P_ARRAY:
        if(v.k!=V_ARRAY||v.as.a->n!=p->n)return false;
        for(size_t i=0;i<p->n;i++)if(!pattern_match(p->items[i],v.as.a->v[i],env,r))return false;
        return true;
    }
    return false;
}
static bool add_array(Array*a,Value x,Token t,Runtime*r){if(a->elem==FLOAT_T&&x.k==V_INT)x=vf((double)x.as.i);if(a->elem!=ANY_T&&value_tag(x)!=a->elem){fail_at(r,t,"猫窝类型不合：需要%s",type_name(a->elem));return false;}if(a->n==a->cap){size_t c=a->cap?a->cap*2:8;a->v=grow(a->v,a->n,c,sizeof(Value));a->cap=c;}a->v[a->n++]=x;return true;}
static Value native(const char*n){Value v={.k=V_NATIVE};v.as.s=copy(n);return v;}
static void function_arity(Function*f){for(size_t i=0;i<f->n;i++){if(f->params[i].variadic)f->variadic=true;else if(!f->params[i].default_value)f->required++;}}
static Value call_function(Function*f,Value*args,char**arg_names,size_t n,Token t,Runtime*r);
static bool range_count(Value v,uint64_t*out){if(v.k!=V_RANGE)return false;*out=v.as.range->n;return true;}
static bool range_item(Value v,uint64_t idx,Value*out){if(v.k!=V_RANGE)return false;uint64_t n;if(!range_count(v,&n)||idx>=n)return false;__int128 x=(__int128)v.as.range->start+(__int128)idx*v.as.range->step;if(x<INT64_MIN||x>INT64_MAX)return false;*out=vi((int64_t)x);return true;}
static bool normalize_slice(uint64_t length,int64_t start,int64_t stop,int64_t step,__int128*a,__int128*b,uint64_t*out){if(!step)return false;__int128 len=(__int128)length,x=start,y=stop,st=step;if(st>0){if(x<0)x+=len;if(y<0)y+=len;if(x<0)x=0;if(x>len)x=len;if(y<0)y=0;if(y>len)y=len;*out=x<y?(uint64_t)((y-x+st-1)/st):0;}else{if(x<0)x+=len;if(y<0)y+=len;if(x<0)x=-1;if(x>=len)x=len-1;if(y<0)y=-1;if(y>=len)y=len-1;__int128 mag=-st;*out=x>y?(uint64_t)((x-y+mag-1)/mag):0;}*a=x;*b=y;return true;}
static int value_order(Value a,Value b){if(a.k==V_INT&&b.k==V_INT)return a.as.i<b.as.i?-1:a.as.i>b.as.i?1:0;if(numeric(a)&&numeric(b)){long double x=a.k==V_INT?(long double)a.as.i:(long double)a.as.f,y=b.k==V_INT?(long double)b.as.i:(long double)b.as.f;return x<y?-1:x>y?1:0;}return strcmp(a.as.s,b.as.s);}
static Value call_native(const char*n,Value*args,size_t count,Token at,Runtime*r){
    if(!strcmp(n,"区间")){if(count<2||count>3){fail_at(r,at,"区间需要两个或三个参数");return vn();}if(args[0].k!=V_INT||args[1].k!=V_INT||(count==3&&args[2].k!=V_INT)){fail_at(r,at,"区间参数必须是吕布整数");return vn();}int64_t step=count==3?args[2].as.i:(args[0].as.i<=args[1].as.i?1:-1);if(step==0){fail_at(r,at,"区间步长不能为零");return vn();}return vrange(args[0].as.i,args[1].as.i,step);}
    if(!strcmp(n,"排序")){
        if((count!=1&&count!=2)||args[0].k!=V_ARRAY){fail_at(r,at,"排序需要猫窝数组，可选第二个参数为比较哈基米");return vn();}
        if(count==2&&args[1].k!=V_FUNC){fail_at(r,at,"排序的第二个参数必须是比较哈基米");return vn();}
        Array*src=args[0].as.a;Value out=va(ANY_T);
        for(size_t i=0;i<src->n;i++)if(!add_array(out.as.a,src->v[i],at,r))return vn();
        if(!src->n)return out;
        if(count==1){
            Value first=src->v[0];bool nums=numeric(first),strings=first.k==V_STRING;
            if(!nums&&!strings){fail_at(r,at,"排序只支持全数字或全老吴字符串的数组，或提供比较哈基米");return vn();}
            for(size_t i=1;i<src->n;i++)if((nums&&!numeric(src->v[i]))||(strings&&src->v[i].k!=V_STRING)){fail_at(r,at,"排序数组必须全部是数字，或全部是字符串");return vn();}
        }
        if(src->n<2)return out;
        Value*tmp=mem(src->n*sizeof(Value));
        for(size_t width=1;width<src->n;){
            size_t stride=width>src->n-width?src->n:width*2;
            for(size_t lo=0;lo<src->n;lo+=stride){
                size_t mid=lo+width;if(mid>src->n)mid=src->n;size_t hi=lo+stride;if(hi>src->n)hi=src->n;
                size_t i=lo,j=mid,k=lo;
                while(i<mid&&j<hi){
                    int ord;
                    if(count==2){Value av[2]={out.as.a->v[i],out.as.a->v[j]};Value cmp=call_function(args[1].as.fn,av,NULL,2,at,r);if(r->failed||r->throwing)return vn();if(cmp.k==V_INT)ord=cmp.as.i<0?-1:cmp.as.i>0?1:0;else if(cmp.k==V_FLOAT&&isfinite(cmp.as.f))ord=cmp.as.f<0?-1:cmp.as.f>0?1:0;else{fail_at(r,at,"排序比较哈基米必须返回有限数字");return vn();}}
                    else ord=value_order(out.as.a->v[i],out.as.a->v[j]);
                    tmp[k++]=ord<=0?out.as.a->v[i++]:out.as.a->v[j++];
                }
                while(i<mid)tmp[k++]=out.as.a->v[i++];while(j<hi)tmp[k++]=out.as.a->v[j++];
            }
            memcpy(out.as.a->v,tmp,src->n*sizeof(Value));if(width>src->n/2)break;width*=2;
        }
        return out;
    }
    if(!strcmp(n,"切片")){if(count<3||count>4){fail_at(r,at,"切片需要容器、start、stop，可选 step");return vn();}if((args[0].k!=V_ARRAY&&args[0].k!=V_STRING&&args[0].k!=V_RANGE)||args[1].k!=V_INT||args[2].k!=V_INT||(count==4&&args[3].k!=V_INT)){fail_at(r,at,"切片需要数组/字符串/区间以及吕布整数下标");return vn();}int64_t step=count==4?args[3].as.i:1;if(!step){fail_at(r,at,"切片步长不能为零");return vn();}Value src=args[0];uint64_t length=0;size_t *offsets=NULL;size_t bytes=0;if(src.k==V_ARRAY)length=src.as.a->n;else if(src.k==V_RANGE)length=src.as.range->n;else{bytes=strlen(src.as.s);offsets=mem((bytes+1)*sizeof(size_t));for(size_t i=0;i<bytes;){offsets[length++]=i;unsigned char c=(unsigned char)src.as.s[i];size_t w=c<0x80?1:(c<0xe0?2:(c<0xf0?3:4));i+=w;}offsets[length]=bytes;}__int128 first,last;uint64_t n;if(!normalize_slice(length,args[1].as.i,args[2].as.i,step,&first,&last,&n)){fail_at(r,at,"切片步长不能为零");return vn();}if(src.k==V_RANGE){if(!n)return vrange(0,0,1);Value begin;if(first<0||first>UINT64_MAX||!range_item(src,(uint64_t)first,&begin)){fail_at(r,at,"区间切片起点溢出");return vn();}__int128 stride=(__int128)src.as.range->step*step;__int128 stopx=(__int128)begin.as.i+stride*(__int128)n;if(stride<INT64_MIN||stride>INT64_MAX||stopx<INT64_MIN||stopx>INT64_MAX){if(n>STEP_LIMIT){fail_at(r,at,"区间切片步长过大，无法安全展开");return vn();}Value out=va(ANY_T);for(uint64_t i=0;i<n;i++){__int128 ix=first+(__int128)i*step;Value item;if(ix<0||ix>UINT64_MAX||!range_item(src,(uint64_t)ix,&item)||!add_array(out.as.a,item,at,r))return vn();}return out;}Value out=vrange(begin.as.i,(int64_t)stopx,(int64_t)stride);out.as.range->n=n;return out;}if(n>STEP_LIMIT){fail_at(r,at,"切片结果超过一千万个项目");return vn();}if(src.k==V_ARRAY){Value out=va(src.as.a->elem);for(uint64_t i=0;i<n;i++){__int128 ix=first+(__int128)i*step;if(ix<0||ix>SIZE_MAX||!add_array(out.as.a,src.as.a->v[(size_t)ix],at,r))return vn();}return out;}char*outbuf=mem(bytes+1);size_t used=0;for(uint64_t i=0;i<n;i++){__int128 ix=first+(__int128)i*step;if(ix<0||ix>=length){fail_at(r,at,"字符串切片下标溢出");return vn();}size_t lo=offsets[(size_t)ix],hi=offsets[(size_t)ix+1],w=hi-lo;memcpy(outbuf+used,src.as.s+lo,w);used+=w;}outbuf[used]=0;return vs(outbuf);}
    if(!strcmp(n,"映射")||!strcmp(n,"筛选")||!strcmp(n,"折叠")||!strcmp(n,"任一")||!strcmp(n,"全都")){
        bool ismap=!strcmp(n,"映射"), isfilter=!strcmp(n,"筛选"), isfold=!strcmp(n,"折叠"), isany=!strcmp(n,"任一"), isall=!strcmp(n,"全都");
        size_t need=isfold?3:2;if(count!=need){fail_at(r,at,"%s参数数量不对",n);return vn();}
        Value container=args[0],fn=args[isfold?2:1];if(fn.k!=V_FUNC){fail_at(r,at,"%s需要哈基米函数回调",n);return vn();}
        uint64_t total=0;if(container.k==V_ARRAY)total=container.as.a->n;else if(container.k==V_RANGE){if(!range_count(container,&total)){fail_at(r,at,"区间长度溢出");return vn();}}else{fail_at(r,at,"%s只支持数组或区间",n);return vn();}
        Value out=va(ANY_T),acc=isfold?args[1]:vn();
        for(uint64_t i=0;i<total;i++){Value item=vn();if(container.k==V_ARRAY)item=container.as.a->v[i];else if(!range_item(container,i,&item)){fail_at(r,at,"区间迭代溢出");return vn();}Value av[2],got;
            if(isfold){av[0]=acc;av[1]=item;got=call_function(fn.as.fn,av,NULL,2,at,r);acc=got;}else{av[0]=item;got=call_function(fn.as.fn,av,NULL,1,at,r);}if(r->failed||r->throwing)return vn();
            if(ismap){if(!add_array(out.as.a,got,at,r))return vn();}else if(isfilter){if(truthy(got)&&!add_array(out.as.a,item,at,r))return vn();}else if(isany){if(truthy(got))return vb(true);}else if(isall){if(!truthy(got))return vb(false);}
        }
        if(isfold)return acc;if(isany)return vb(false);if(isall)return vb(true);return out;
    }
    if(!strcmp(n,"长度")){if(count!=1){fail_at(r,at,"长度需要一个参数");return vn();}if(args[0].k==V_ARRAY)return vi((int64_t)args[0].as.a->n);if(args[0].k==V_MAP)return vi((int64_t)args[0].as.m->n);if(args[0].k==V_RANGE){uint64_t n;if(!range_count(args[0],&n)||n>INT64_MAX){fail_at(r,at,"区间长度超出吕布整数范围");return vn();}return vi((int64_t)n);}if(args[0].k==V_STRING){int64_t c=0;for(unsigned char*p=(unsigned char*)args[0].as.s;*p;p++)if((*p&0xc0)!=0x80)c++;return vi(c);}fail_at(r,at,"长度只接受字符串、数组、区间或猫谱");return vn();}
    if(!strcmp(n,"加入")){if(count!=2){fail_at(r,at,"加入需要数组和值");return vn();}if(args[0].k!=V_ARRAY){fail_at(r,at,"加入的第一个参数必须是数组");return vn();}add_array(args[0].as.a,args[1],at,r);return args[0];}
    if(!strcmp(n,"吸猫")){if(count!=1||args[0].k!=V_STRING){fail_at(r,at,"吸猫需要一个字符串");return vn();}return args[0];}
    if(!strcmp(n,"键们")){if(count!=1){fail_at(r,at,"键们需要一个猫谱");return vn();}if(args[0].k!=V_MAP){fail_at(r,at,"键们的参数必须是猫谱");return vn();}Value out=va(STR_T);for(size_t i=0;i<args[0].as.m->n;i++)if(!add_array(out.as.a,vs(args[0].as.m->keys[i]),at,r))return vn();return out;}
    if(!strcmp(n,"值们")){if(count!=1){fail_at(r,at,"值们需要一个猫谱");return vn();}if(args[0].k!=V_MAP){fail_at(r,at,"值们的参数必须是猫谱");return vn();}Value out=va(ANY_T);for(size_t i=0;i<args[0].as.m->n;i++)if(!add_array(out.as.a,args[0].as.m->values[i],at,r))return vn();return out;}
    if(!strcmp(n,"有无")){if(count!=2){fail_at(r,at,"有无需要容器和要查找的项目");return vn();}Value container=args[0],needle=args[1];if(container.k==V_MAP){if(needle.k!=V_STRING){fail_at(r,at,"猫谱查键时，第二个参数必须是老吴字符串");return vn();}return vb(map_has(container.as.m,needle.as.s));}if(container.k==V_ARRAY){for(size_t i=0;i<container.as.a->n;i++)if(same(container.as.a->v[i],needle))return vb(true);return vb(false);}if(container.k==V_STRING){if(needle.k!=V_STRING){fail_at(r,at,"字符串查找时，第二个参数必须是老吴字符串");return vn();}return vb(strstr(container.as.s,needle.as.s)!=NULL);}fail_at(r,at,"有无的第一个参数必须是猫谱、数组或字符串");return vn();}
    if(!strcmp(n,"删掉")){if(count!=2){fail_at(r,at,"删掉需要猫谱和字符串键");return vn();}if(args[0].k!=V_MAP){fail_at(r,at,"删掉的第一个参数必须是猫谱");return vn();}if(args[1].k!=V_STRING){fail_at(r,at,"删掉的第二个参数必须是老吴字符串键");return vn();}return vb(map_delete(args[0].as.m,args[1].as.s));}
    if(!strcmp(n,"类型名")){if(count!=1){fail_at(r,at,"类型名需要一个参数");return vn();}return vs(type_name(value_tag(args[0])));}
    fail_at(r,at,"这个猫猫内建函数还没有接线");return vn();
}
static bool set_target(Expr*target,Value value,Env*env,Runtime*r){if(target->k==VAR){Binding*b=lookup(env,target->t.s);if(!b){fail_at(r,target->t,"变量“%s”还没声明",target->t.s);return false;}return setval(b,value,target->t,r);}if(target->k==GET){Value base=eval(target->a,env,r);if(r->failed||r->throwing)return false;if(base.k==V_MAP)return map_set(base.as.m,target->t.s,value);if(base.k==V_INSTANCE)return map_set(base.as.obj->fields,target->t.s,value);fail_at(r,target->t,"属性赋值需要猫谱或猫猫实例");return false;}if(target->k==INDEX){Value base=eval(target->a,env,r),key=eval(target->b,env,r);if(r->failed||r->throwing)return false;if(base.k==V_ARRAY&&key.k==V_INT&&key.as.i>=0&&(uint64_t)key.as.i<base.as.a->n){if(base.as.a->elem==FLOAT_T&&value.k==V_INT)value=vf((double)value.as.i);if(base.as.a->elem!=ANY_T&&value_tag(value)!=base.as.a->elem){fail_at(r,target->t,"不能把不同类型的猫放进这个数组");return false;}base.as.a->v[key.as.i]=value;return true;}if(base.k==V_MAP&&key.k==V_STRING){map_set(base.as.m,key.as.s,value);return true;}fail_at(r,target->t,"这个目标不能赋值");return false;}fail_at(r,target->t,"赋值左边必须是变量或数组下标");return false;}
static Value call_function(Function*f,Value*args,char**arg_names,size_t n,Token t,Runtime*r){
    if(r->calls>=DEPTH_LIMIT){fail_at(r,t,"递归超过 128 层，猫先歇会儿");return vn();}
    Value*bound=f->n?mem(f->n*sizeof(Value)):NULL;bool*provided=f->n?mem(f->n*sizeof(bool)):NULL;for(size_t i=0;i<f->n;i++){bound[i]=vn();provided[i]=false;}
    Value*extras=NULL;size_t nextras=0,ecap=0,pos=0;bool saw_named=false;
    for(size_t ai=0;ai<n;ai++){char*name=arg_names?arg_names[ai]:NULL;if(name){saw_named=true;size_t found=SIZE_MAX;for(size_t j=0;j<f->n;j++)if(!f->params[j].variadic&&!strcmp(f->params[j].name,name)){found=j;break;}if(found==SIZE_MAX){fail_at(r,t,"哈基米“%s”没有名为“%s”的参数",f->name,name);return vn();}if(provided[found]){fail_at(r,t,"哈基米“%s”的参数“%s”重复传入",f->name,name);return vn();}provided[found]=true;bound[found]=args[ai];continue;}if(saw_named){fail_at(r,t,"命名参数后不能再放位置参数");return vn();}while(pos<f->n&&f->params[pos].variadic)pos++;if(pos<f->n){if(f->params[pos].variadic){/* unreachable: variadic is last */}else{if(provided[pos]){fail_at(r,t,"哈基米“%s”的位置参数重复绑定",f->name);return vn();}provided[pos]=true;bound[pos]=args[ai];pos++;continue;}}if(f->variadic){if(nextras==ecap){size_t c=ecap?ecap*2:8;extras=grow(extras,nextras,c,sizeof(Value));ecap=c;}extras[nextras++]=args[ai];}else{fail_at(r,t,"哈基米“%s”参数过多",f->name);return vn();}}
    /* Arity is checked after binding: a call such as f(b: 2) has one
       argument syntactically, but may still be missing required a. */
    for(size_t i=0;i<f->n;i++)
        if(!f->params[i].variadic&&!provided[i]&&!f->params[i].default_value){
            fail_at(r,t,"哈基米“%s”缺少参数“%s”（需要至少%zu个参数%s）",f->name,f->params[i].name,f->required,f->variadic?"（末尾可变）":"");
            return vn();
        }
    r->calls++;Env*e=env_new(f->closure);
    for(size_t i=0;i<f->n;i++){Param*q=&f->params[i];Value v;Type pt=q->type;
        if(q->variadic){v=va(q->type.tag);pt=(Type){ARRAY_T,q->type.tag};for(size_t j=0;j<nextras;j++)add_array(v.as.a,extras[j],q->t,r);}
        else if(provided[i])v=bound[i];
        else if(q->default_value)v=eval(q->default_value,e,r);
        else v=vn();
        if(r->failed||r->throwing){r->calls--;return vn();}
        if(!define(e,q->name,pt,v,false,q->t,r)){r->calls--;return vn();}
    }
    Outcome o=execute(f->body,e,r);r->calls--;
    if(o.flow==BROKEN||o.flow==CONTINUED){fail_at(r,t,"跳出/继续不能逃出函数");return vn();}
    if(o.flow==THROWN){r->throwing=true;r->thrown=o.v;return vn();}
    if(o.flow==FAILED||r->failed)return vn();if(o.flow!=RETURNED)o.v=vn();
    if(!type_ok(f->result,o.v)){fail_at(r,t,"函数约定返回%s，实际返回%s",type_name(f->result.tag),type_name(value_tag(o.v)));return vn();}
    constrain(f->result,o.v);if(f->result.tag==FLOAT_T&&o.v.k==V_INT)o.v=vf((double)o.v.as.i);return o.v;
}
static Value method(Value receiver,const char*name,Token t,Runtime*r){for(CatClass*c=receiver.as.obj->cls;c;c=c->base)for(Stmt*s=c->methods;s;s=s->next)if(!strcmp(s->name,name)){Env*bound=env_new(c->closure);Type any={ANY_T,ANY_T};define(bound,"本喵",any,receiver,true,t,r);Function*f=mem(sizeof(Function));f->name=s->name;f->params=s->params;f->n=s->np;f->result=s->type;f->body=s->body;f->closure=bound;function_arity(f);Value v={.k=V_FUNC};v.as.fn=f;return v;}return vn();}
static bool has_method(CatClass*c,const char*n){for(;c;c=c->base)for(Stmt*s=c->methods;s;s=s->next)if(!strcmp(s->name,n))return true;return false;}
static Value construct(CatClass*c,Value*args,char**arg_names,size_t n,Token t,Runtime*r){Value v={.k=V_INSTANCE};v.as.obj=mem(sizeof(Instance));v.as.obj->cls=c;v.as.obj->fields=vm().as.m;if(has_method(c,"出生")){Value f=method(v,"出生",t,r);call_function(f.as.fn,args,arg_names,n,t,r);}else if(n)fail_at(r,t,"没有出生方法的猫咖不接受参数");return v;}
static Value eval_inner(Expr*,Env*,Runtime*);
static Value eval(Expr*e,Env*env,Runtime*r){if(!e||r->failed||r->throwing)return vn();if(++r->eval_depth>512){r->eval_depth--;fail_at(r,e->t,"表达式求值超过 512 层");return vn();}Value v=eval_inner(e,env,r);r->eval_depth--;if(v.k==V_FLOAT&&!isfinite(v.as.f)){fail_at(r,e->t,"浮点数超出有限范围");return vn();}return v;}
static Value eval_inner(Expr*e,Env*env,Runtime*r){if(!e||r->failed)return vn();if(++r->steps>STEP_LIMIT){fail_at(r,e->t,"执行超过一千万步，防止猫无限转圈");return vn();}switch(e->k){
case CACHED:return *(Value*)e->cached;
case LAMBDA:{Function*f=mem(sizeof(Function));f->name="匿名哈基米";f->params=e->params;f->n=e->np;f->result=e->type;f->body=e->body;f->closure=env;function_arity(f);Value v={.k=V_FUNC};v.as.fn=f;return v;}
case LITERAL:if(e->t.k==NUMBER)return e->t.integral?vi(e->t.i):vf(e->t.f);if(e->t.k==STRING)return vs(e->t.s);if(!strcmp(e->t.s,"真"))return vb(true);if(!strcmp(e->t.s,"假"))return vb(false);return vn();
case VAR:{if(builtin_name(e->t.s))return native(e->t.s);Binding*b=lookup(env,e->t.s);if(!b){fail_at(r,e->t,"找不到叫“%s”的猫",e->t.s);return vn();}return b->v;}
case ARRAY:{Value v=va(ANY_T);for(size_t i=0;i<e->n;i++)if(!add_array(v.as.a,eval(e->items[i],env,r),e->t,r))return vn();return v;}
case MAP:{Value v=vm();for(size_t i=0;i+1<e->n;i+=2){Value k=eval(e->items[i],env,r);if(k.k!=V_STRING){fail_at(r,e->t,"猫谱的键需要字符串");return vn();}map_set(v.as.m,k.as.s,eval(e->items[i+1],env,r));}return v;}
case UNARY:{Value x=eval(e->a,env,r);if(r->failed||r->throwing)return vn();if(e->t.k==NOT)return vb(!truthy(x));if(e->t.k==ADD&&numeric(x))return x;if(e->t.k==SUB&&x.k==V_INT){if(x.as.i==INT64_MIN){fail_at(r,e->t,"整数取负溢出");return vn();}return vi(-x.as.i);}if(e->t.k==SUB&&x.k==V_FLOAT)return vf(-x.as.f);fail_at(r,e->t,"一元运算只适用于数字或布尔值");return vn();}
case POSTFIX:{if(e->a->k!=VAR){fail_at(r,e->t,"自增/自减只适用于变量");return vn();}Binding*b=lookup(env,e->a->t.s);if(!b||b->v.k!=V_INT){fail_at(r,e->t,"自增/自减需要整数变量");return vn();}Value old=b->v;if((e->t.k==INC&&old.as.i==INT64_MAX)||(e->t.k==DEC&&old.as.i==INT64_MIN)){fail_at(r,e->t,"整数自增/自减溢出");return vn();}setval(b,vi(old.as.i+(e->t.k==INC?1:-1)),e->t,r);return old;}
case INDEX:{Value a=eval(e->a,env,r);if(r->failed||r->throwing)return vn();if(e->optional&&a.k==V_NULL)return vn();Value i=eval(e->b,env,r);if(r->failed||r->throwing)return vn();if(a.k==V_ARRAY&&i.k==V_INT){if(i.as.i<0||(uint64_t)i.as.i>=a.as.a->n){fail_at(r,e->t,"数组下标不在猫窝里");return vn();}return a.as.a->v[i.as.i];}if(a.k==V_MAP&&i.k==V_STRING)return map_get(a.as.m,i.as.s);if(a.k==V_STRING&&i.k==V_INT){if(i.as.i<0){fail_at(r,e->t,"字符串下标越界");return vn();}size_t at=0;int64_t count=0;while(a.as.s[at]&&count<i.as.i){at++;while(((unsigned char)a.as.s[at]&0xc0)==0x80)at++;count++;}if(!a.as.s[at]){fail_at(r,e->t,"字符串下标越界");return vn();}size_t end=at+1;while(((unsigned char)a.as.s[end]&0xc0)==0x80)end++;return vs(slice(a.as.s+at,end-at));}fail_at(r,e->t,"下标需要数组/字典/字符串以及有效键");return vn();}
case GET:{Value a=eval(e->a,env,r);if(r->failed||r->throwing)return vn();if(e->optional&&a.k==V_NULL)return vn();if(a.k==V_MAP)return map_get(a.as.m,e->t.s);if(a.k==V_INSTANCE){for(size_t i=0;i<a.as.obj->fields->n;i++)if(!strcmp(a.as.obj->fields->keys[i],e->t.s))return a.as.obj->fields->values[i];return method(a,e->t.s,e->t,r);}fail_at(r,e->t,"点号属性需要猫谱或猫猫实例");return vn();}
case SET:{
    Expr target=*e->a, receiver={0}, index={0};
    Value base=vn(), key=vn();
    if(target.k==GET||target.k==INDEX){
        base=eval(target.a,env,r);
        if(target.k==INDEX)key=eval(target.b,env,r);
        if(r->failed||r->throwing)return vn();
        receiver.k=CACHED;receiver.cached=&base;target.a=&receiver;
        if(target.k==INDEX){index.k=CACHED;index.cached=&key;target.b=&index;}
    }else if(target.k!=VAR){fail_at(r,e->t,"赋值左边必须是变量、属性或下标");return vn();}
    Value v;
    if(e->t.k==ASSIGN)v=eval(e->b,env,r);
    else {Expr operation=*e;operation.k=BINARY;operation.a=&target;
        switch(e->t.k){case ADDEQ:operation.t.k=ADD;break;case SUBEQ:operation.t.k=SUB;break;case MULEQ:operation.t.k=MUL;break;case DIVEQ:operation.t.k=DIV;break;case MODEQ:operation.t.k=MOD;break;default:break;}
        v=eval(&operation,env,r);
    }
    if(!r->failed&&!r->throwing)set_target(&target,v,env,r);
    return v;}

case CALL:{Value fn=eval(e->a,env,r);if(r->failed||r->throwing)return vn();Value*args=e->n?mem(e->n*sizeof(Value)):NULL;for(size_t i=0;i<e->n;i++)args[i]=eval(e->items[i],env,r);if(r->failed||r->throwing)return vn();if(fn.k==V_CLASS)return construct(fn.as.cls,args,e->arg_names,e->n,e->t,r);if(fn.k==V_NATIVE){for(size_t i=0;i<e->n;i++)if(e->arg_names&&e->arg_names[i]){fail_at(r,e->t,"内建函数暂不支持命名参数");return vn();}return call_native(fn.as.s,args,e->n,e->t,r);}if(fn.k!=V_FUNC){fail_at(r,e->t,"这个东西不是可调用的哈基米");return vn();}return call_function(fn.as.fn,args,e->arg_names,e->n,e->t,r);}
case BINARY:{Value a=eval(e->a,env,r);if(r->failed||r->throwing)return vn();if(e->t.k==AND&&!truthy(a))return vb(false);if(e->t.k==OR&&truthy(a))return vb(true);if(e->t.k==COALESCE&&a.k!=V_NULL)return a;Value b=eval(e->b,env,r);if(r->failed||r->throwing)return vn();switch(e->t.k){case COALESCE:return b;case AND:return vb(truthy(b));case OR:return vb(truthy(b));case EQ:return vb(same(a,b));case NE:return vb(!same(a,b));default:break;}if(e->t.k==ADD&&a.k==V_STRING&&b.k==V_STRING){size_t n=strlen(a.as.s)+strlen(b.as.s)+1;char*s=mem(n);strcpy(s,a.as.s);strcat(s,b.as.s);return vs(s);}if(e->t.k==ADD&&a.k==V_ARRAY&&b.k==V_ARRAY){Value x=va(ANY_T);for(size_t i=0;i<a.as.a->n;i++)add_array(x.as.a,a.as.a->v[i],e->t,r);for(size_t i=0;i<b.as.a->n;i++)add_array(x.as.a,b.as.a->v[i],e->t,r);return x;}if((e->t.k==LT||e->t.k==LE||e->t.k==GT||e->t.k==GE)&&a.k==V_STRING&&b.k==V_STRING){int c=strcmp(a.as.s,b.as.s);return vb(e->t.k==LT?c<0:e->t.k==LE?c<=0:e->t.k==GT?c>0:c>=0);}if(!numeric(a)||!numeric(b)){fail_at(r,e->t,"该运算需要数字");return vn();}double x=number(a),y=number(b);bool ints=a.k==V_INT&&b.k==V_INT;switch(e->t.k){case ADD:if(ints&&((b.as.i>0&&a.as.i>INT64_MAX-b.as.i)||(b.as.i<0&&a.as.i<INT64_MIN-b.as.i))){fail_at(r,e->t,"整数加法溢出");return vn();}return ints?vi(a.as.i+b.as.i):vf(x+y);case SUB:if(ints&&((b.as.i<0&&a.as.i>INT64_MAX+b.as.i)||(b.as.i>0&&a.as.i<INT64_MIN+b.as.i))){fail_at(r,e->t,"整数减法溢出");return vn();}return ints?vi(a.as.i-b.as.i):vf(x-y);case MUL:if(ints){if((a.as.i>0&&(b.as.i>0?a.as.i>INT64_MAX/b.as.i:b.as.i<INT64_MIN/a.as.i))||(a.as.i<0&&(b.as.i>0?a.as.i<INT64_MIN/b.as.i:b.as.i<0&&a.as.i<INT64_MAX/b.as.i))){fail_at(r,e->t,"整数乘法溢出");return vn();}return vi(a.as.i*b.as.i);}return vf(x*y);case DIV:if(y==0){fail_at(r,e->t,"除数不能为零");return vn();}if(ints){if(a.as.i==INT64_MIN&&b.as.i==-1){fail_at(r,e->t,"整数除法溢出");return vn();}return vi(a.as.i/b.as.i);}return vf(x/y);case MOD:if(!ints||b.as.i==0){fail_at(r,e->t,"取模需要两个整数且除数不能为零");return vn();}if(a.as.i==INT64_MIN&&b.as.i==-1)return vi(0);return vi(a.as.i%b.as.i);case LT:return vb(ints?a.as.i<b.as.i:x<y);case LE:return vb(ints?a.as.i<=b.as.i:x<=y);case GT:return vb(ints?a.as.i>b.as.i:x>y);case GE:return vb(ints?a.as.i>=b.as.i:x>=y);default:break;}}return vn();}
return vn();}
static Outcome out(Flow f,Value v){return(Outcome){f,v};}
static Outcome run_list(Stmt*s,Env*e,Runtime*r){for(;s&&!r->failed;s=s->next){if(++r->steps>STEP_LIMIT){fail_at(r,s->t,"执行超过一千万步");break;}Outcome o=execute(s,e,r);if(o.flow!=NORMAL)return o;}return out(r->failed?FAILED:NORMAL,vn());}
static Outcome execute_inner(Stmt*,Env*,Runtime*);
static Outcome execute(Stmt*s,Env*env,Runtime*r){if(r->throwing)return out(THROWN,r->thrown);Outcome o=execute_inner(s,env,r);if(r->throwing)return out(THROWN,r->thrown);return o;}
static Outcome execute_inner(Stmt*s,Env*env,Runtime*r){if(!s)return out(NORMAL,vn());if(r->failed||r->throwing)return out(r->throwing?THROWN:FAILED,r->throwing?r->thrown:vn());switch(s->k){
case BLOCK:return run_list(s->body,env_new(env),r);
case PRINT:{size_t count=s->e->n,used=0;Value*vals=count?mem(count*sizeof(Value)):NULL;for(size_t i=0;i<count;i++){vals[i]=eval(s->e->items[i],env,r);if(r->failed||r->throwing)return out(r->throwing?THROWN:FAILED,r->throwing?r->thrown:vn());}if(r->printbuf)r->printbuf[0]=0;for(size_t i=0;i<count;i++){if(i){if(used+1>=65536){fail_at(r,s->t,"猫猫输出太长");return out(FAILED,vn());}r->printbuf[used++]=32;r->printbuf[used]=0;}if(!value_text(vals[i],r->printbuf+used,65536-used,0)){fail_at(r,s->t,"猫猫输出太长");return out(FAILED,vn());}used+=strlen(r->printbuf+used);}for(int j=0;j<s->repeat;j++)puts(r->printbuf?r->printbuf:"");return out(NORMAL,vn());}
case DECL:{Value v=s->e?eval(s->e,env,r):default_value(s->type);if(!r->failed&&!r->throwing)define(env,s->name,s->type,v,s->fixed,s->t,r);return out(r->failed?FAILED:NORMAL,vn());}
case FUN:{Function*f=mem(sizeof(Function));f->name=s->name;f->params=s->params;f->n=s->np;f->result=s->type;f->body=s->body;f->closure=env;function_arity(f);Value v={.k=V_FUNC};v.as.fn=f;Type t={FUNC_T,ANY_T};define(env,s->name,t,v,true,s->t,r);return out(r->failed?FAILED:NORMAL,vn());}
case RETURN:return out(RETURNED,s->e?eval(s->e,env,r):vn());
case IF:{Value c=eval(s->cond,env,r);if(r->failed||r->throwing)return out(r->throwing?THROWN:FAILED,r->throwing?r->thrown:vn());return execute(truthy(c)?s->body:s->other,env,r);}
case WHILE:{unsigned count=0;for(;;){Value c=eval(s->cond,env,r);if(r->failed||!truthy(c))break;if(++count>STEP_LIMIT){fail_at(r,s->t,"哈气循环太久了");break;}Outcome o=execute(s->body,env,r);if(o.flow==RETURNED||o.flow==THROWN||o.flow==FAILED)return o;if(o.flow==BROKEN)break;}return out(r->failed?FAILED:NORMAL,vn());}
case FOR:{Env*loop=env_new(env);if(s->init){Outcome o=execute(s->init,loop,r);if(o.flow!=NORMAL)return o;}unsigned count=0;for(;;){if(s->cond){Value c=eval(s->cond,loop,r);if(r->failed||!truthy(c))break;}if(++count>STEP_LIMIT){fail_at(r,s->t,"巡逻循环太久了");break;}Outcome o=execute(s->body,loop,r);if(o.flow==RETURNED||o.flow==THROWN||o.flow==FAILED)return o;if(o.flow==BROKEN)break;if(s->step)eval(s->step,loop,r);if(r->failed)break;}return out(r->failed?FAILED:NORMAL,vn());}
case EACH:{Value v=eval(s->e,env,r);if(r->failed||r->throwing)return out(r->throwing?THROWN:FAILED,r->throwing?r->thrown:vn());Value*items=NULL;size_t count=0;bool lazy=false;if(v.k==V_ARRAY){count=v.as.a->n;}else if(v.k==V_RANGE){uint64_t n;if(!range_count(v,&n)||n>SIZE_MAX){fail_at(r,s->t,"区间长度超出平台范围");return out(FAILED,vn());}count=(size_t)n;lazy=true;}else if(v.k==V_MAP){count=v.as.m->n;items=count?mem(count*sizeof(Value)):NULL;for(size_t i=0;i<count;i++)items[i]=vs(v.as.m->keys[i]);}else if(v.k==V_STRING){size_t bytes=strlen(v.as.s);for(size_t at=0;at<bytes;){unsigned char c=(unsigned char)v.as.s[at];size_t width=c<0x80?1:(c<0xe0?2:(c<0xf0?3:4));at+=width;count++;}items=count?mem(count*sizeof(Value)):NULL;size_t at=0;for(size_t i=0;i<count;i++){unsigned char c=(unsigned char)v.as.s[at];size_t width=c<0x80?1:(c<0xe0?2:(c<0xf0?3:4));items[i]=vs(slice(v.as.s+at,width));at+=width;}}else{fail_at(r,s->t,"逐只需要数组、区间、猫谱或字符串");return out(FAILED,vn());}Env*loop=env_new(env);Type t={ANY_T,ANY_T};define(loop,s->name,t,vn(),false,s->t,r);Binding*b=lookup(loop,s->name);for(size_t i=0;i<count&&!r->failed;i++){if(lazy){__int128 x=(__int128)v.as.range->start+(__int128)i*v.as.range->step;if(x<INT64_MIN||x>INT64_MAX){fail_at(r,s->t,"区间迭代溢出");break;}b->v=vi((int64_t)x);}else b->v=v.k==V_ARRAY?v.as.a->v[i]:items[i];Outcome o=execute(s->body,loop,r);if(o.flow==RETURNED||o.flow==THROWN||o.flow==FAILED)return o;if(o.flow==BROKEN)break;}return out(r->failed?FAILED:NORMAL,vn());}
case BREAK:return out(BROKEN,vn());case CONTINUE:return out(CONTINUED,vn());
case EXPR:eval(s->e,env,r);return out(r->failed?FAILED:NORMAL,vn());
case THROW:return out(THROWN,eval(s->e,env,r));
case TRY:{Outcome a=execute(s->body,env,r);if(a.flow==THROWN){r->throwing=false;if(s->other){Env*catchenv=env_new(env);Type t={ANY_T,ANY_T};define(catchenv,s->name,t,a.v,false,s->t,r);a=execute(s->other,catchenv,r);}}if(a.flow==THROWN)r->throwing=false;Outcome z=s->last?execute(s->last,env,r):out(NORMAL,vn());return z.flow!=NORMAL?z:a;}
case ENUM:{Value m=vm();int64_t next=0;for(size_t i=0;i<s->e->n;i+=2){if(i&&!s->e->items[i+1]&&next==INT64_MIN){fail_at(r,s->t,"枚举自动编号溢出");break;}Value val=s->e->items[i+1]?eval(s->e->items[i+1],env,r):vi(next);if(val.k!=V_INT){fail_at(r,s->t,"猫籍枚举值必须是整数");break;}for(size_t j=0;j<m.as.m->n;j++)if(!strcmp(m.as.m->keys[j],s->e->items[i]->t.s))fail_at(r,s->t,"枚举成员名重复");map_set(m.as.m,s->e->items[i]->t.s,val);next=val.as.i==INT64_MAX?INT64_MIN:val.as.i+1;}Type t={MAP_T,ANY_T};if(!r->failed&&!r->throwing)define(env,s->name,t,m,true,s->t,r);return out(r->failed?FAILED:NORMAL,vn());}
case IMPORT:{Value m=import_module(s->name,s->t,r);if(r->failed||r->throwing)return out(r->throwing?THROWN:FAILED,r->thrown);Type any={ANY_T,ANY_T};if(s->name2)define(env,s->name2,any,m,true,s->t,r);else for(size_t i=0;i<m.as.m->n&&!r->failed;i++)define(env,m.as.m->keys[i],any,m.as.m->values[i],false,s->t,r);return out(r->failed?FAILED:NORMAL,vn());}
case CLASS:{CatClass*c=mem(sizeof(CatClass));c->name=s->name;c->methods=s->body;c->closure=env;if(s->name2){Binding*b=lookup(env,s->name2);if(!b||b->v.k!=V_CLASS){fail_at(r,s->t,"继承对象必须是已定义的猫咖");return out(FAILED,vn());}c->base=b->v.as.cls;}for(Stmt*a=c->methods;a;a=a->next)for(Stmt*b=a->next;b;b=b->next)if(!strcmp(a->name,b->name))fail_at(r,b->t,"猫咖方法名字重复");Value v={.k=V_CLASS};v.as.cls=c;Type t={ANY_T,ANY_T};if(!r->failed)define(env,c->name,t,v,true,s->t,r);return out(r->failed?FAILED:NORMAL,vn());}
case MATCH:{
    Value subject=eval(s->e,env,r);
    if(r->failed||r->throwing)return out(r->throwing?THROWN:FAILED,r->throwing?r->thrown:vn());
    for(MatchCase*c=s->cases;c;c=c->next){
        Env*caseenv=env_new(env);
        if(!pattern_match(c->pattern,subject,caseenv,r)){
            if(r->failed||r->throwing)return out(r->throwing?THROWN:FAILED,r->throwing?r->thrown:vn());
            continue;
        }
        if(c->guard){Value g=eval(c->guard,caseenv,r);if(r->failed||r->throwing)return out(r->throwing?THROWN:FAILED,r->throwing?r->thrown:vn());if(!truthy(g))continue;}
        return execute(c->body,caseenv,r);
    }
    return s->other?execute(s->other,env,r):out(NORMAL,vn());
}
}return out(NORMAL,vn());}
static char *read_source(const char*path,size_t*n){FILE*f=fopen(path,"rb");if(!f)return NULL;if(fseek(f,0,SEEK_END)){fclose(f);return NULL;}long z=ftell(f);if(z<0||(unsigned long)z>SOURCE_LIMIT){fclose(f);return NULL;}rewind(f);char*s=mem((size_t)z+1);*n=fread(s,1,(size_t)z,f);fclose(f);s[*n]=0;return s;}
static Value import_module(const char*name,Token t,Runtime*r){if(strlen(name)>2048){fail_at(r,t,"模块路径太长");return vn();}char candidate[PATH_MAX],path[PATH_MAX];if(name[0]=='/')snprintf(candidate,sizeof candidate,"%s",name);else {const char*slash=t.file?strrchr(t.file,'/'):NULL;if(slash)snprintf(candidate,sizeof candidate,"%.*s/%s",(int)(slash-t.file),t.file,name);else snprintf(candidate,sizeof candidate,"%s",name);}if(!realpath(candidate,path)){fail_at(r,t,"找不到串门模块“%s”",name);return vn();}int depth=0;for(Module*m=r->modules;m;m=m->next){if(m->loading)depth++;if(!strcmp(m->path,path)){if(m->loading){fail_at(r,t,"循环串门：%s",path);return vn();}return m->exports;}}if(depth>=32){fail_at(r,t,"模块导入超过 32 层");return vn();}Module*m=mem(sizeof(Module));m->path=copy(path);m->loading=true;m->next=r->modules;r->modules=m;size_t n=0;char*source=read_source(path,&n);if(!source){fail_at(r,t,"模块不可读或超过 4 MiB");return vn();}Lexer l={.s=source,.n=n,.file=m->path,.line=1,.col=1};lex(&l);if(l.bad){r->failed=true;return vn();}Parser p={.v=l.v};Stmt*root=program(&p);if(p.bad){r->failed=true;return vn();}Env*env=env_new(NULL);Outcome o=run_list(root->body,env,r);if(o.flow==THROWN){Module**link=&r->modules;while(*link&&*link!=m)link=&(*link)->next;if(*link)*link=m->next;r->throwing=true;r->thrown=o.v;return vn();}if(r->failed)return vn();m->exports=vm();for(Binding*b=env->head;b;b=b->next)if(b->name[0]!='_')map_set(m->exports.as.m,b->name,b->v);m->loading=false;return m->exports;}
static int compile_source(const char*source,size_t n,const char*file,bool execute_it){Lexer l={.s=source,.n=n,.file=file,.line=1,.col=1};lex(&l);if(l.bad)return 1;Parser p={.v=l.v};Stmt*root=program(&p);if(p.bad)return 1;if(!execute_it){Token t={.file=file,.line=1,.col=1};diagnostic(t,true,"语法检查通过（仅检查当前文件，不执行程序或加载模块）");return 0;}Runtime r={.file=file,.printbuf=mem(65536)};Outcome o=run_list(root->body,env_new(NULL),&r);if(o.flow==RETURNED){fail_at(&r,root->t,"程序最外层不能回窝");return 1;}if(o.flow==BROKEN||o.flow==CONTINUED){fail_at(&r,root->t,"程序最外层不能溜了或嚼口香糖");return 1;}if(o.flow==THROWN){r.throwing=false;char b[1024];value_text(o.v,b,sizeof b,0);fail_at(&r,root->t,"未捕获的炸毛：%s",b);return 1;}return r.failed?1:0;}
static void usage(FILE*f){fputs("miao-code " VERSION " — 纯整活猫语解释器（C11）\n用法：miao run <文件.miao>   运行程序\n      miao check <文件.miao> 只检查语法\n      miao --version\n",f);}
int main(int argc,char**argv){if(argc==2&&(!strcmp(argv[1],"--version")||!strcmp(argv[1],"-v"))){puts("miao-code " VERSION " (C11; 纯整活)");cleanup();return 0;}const char*mode="run",*path=NULL;if(argc==2)path=argv[1];else if(argc==3){mode=argv[1];path=argv[2];}else{usage(stderr);cleanup();return 2;}if(strcmp(mode,"run")&&strcmp(mode,"check")){usage(stderr);cleanup();return 2;}size_t n=0;char*source=read_source(path,&n);if(!source){Token t={.file=path,.line=1,.col=1};diagnostic(t,false,"无法读取文件（超过 4 MiB、文件不存在或无权限）");cleanup();return 2;}int status=compile_source(source,n,path,!strcmp(mode,"run"));cleanup();return status;}
