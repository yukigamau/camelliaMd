// Small, error-tolerant highlighting grammars. No semantic analysis.
const lang = process.env.CAM_LANG || 'cpp';
const keywords = {
 cpp: 'alignas alignof auto bool break case catch char class concept const consteval constexpr constinit continue co_await co_return co_yield decltype default delete do double else enum explicit export extern false float for friend if import inline int long module mutable namespace new noexcept nullptr operator private protected public requires return short signed sizeof static static_cast std struct switch template this throw true try typedef typename union unsigned using virtual void volatile while',
 python: 'False None True and as assert async await break class continue def del elif else except finally for from global if import in is lambda match case nonlocal not or pass raise return try while with yield',
 javascript: 'async await break case catch class const continue debugger default delete do else export extends false finally for from function if import in instanceof let new null of return static super switch this throw true try typeof undefined var void while with yield'
};
module.exports = grammar({
 name: 'cam_' + lang,
 word: $ => $.identifier,
 rules: {
   source_file: $ => repeat(choice($.keyword,$.identifier,$.number,$.comment,$.string,$.punctuation)),
   keyword: _ => choice(...keywords[lang].split(' ')),
   identifier: _ => /[a-zA-Z_$][a-zA-Z0-9_$]*/,
   number: _ => /0[xX][0-9a-fA-F]+|[0-9]+(\.[0-9]+)?([eE][+-]?[0-9]+)?/,
   comment: _ => lang==='python' ? /#[^\n]*/ : token(choice(/\/\/[^\n]*/,/\/\*([^*]|\*+[^*/])*\*+\//)),
   string: _ => token(choice(/"([^"\\\n]|\\.)*"/,/'([^'\\\n]|\\.)*'/,
        lang==='javascript'?/\x60([^\x60\\]|\\.)*\x60/:lang==='python'?/"""([^"]|"[^"]|""[^"])*"""/:/#[a-zA-Z]+/)),
   punctuation: _ => token(prec(-1,/[^\s]/))
 }
});
