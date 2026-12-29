clang::diag::err_template_spec_redecl_global_scope,   // a specialisation inside a namespace of a template outside it
clang::diag::err_template_spec_needs_header,          // "template<>" left out
clang::diag::err_missing_dependent_template_keyword,  // a.b<c>() without "template"
clang::diag::err_explicit_instantiation_out_of_scope, // template class std::x<y>; inside another namespace
clang::diag::err_explicit_instantiation_unqualified_wrong_namespace,
clang::diag::err_undefined_internal_type,            // a template function for a lambda, which is in the game and nowhere in the source
