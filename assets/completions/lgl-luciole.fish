complete -c lgl-luciole -f
complete -c lgl-luciole -n '__fish_use_subcommand' -a '(__fish_complete_directories (commandline -ct))'
complete -c lgl-luciole -n '__fish_use_subcommand' -s h -l help -d 'Show help'
complete -c lgl-luciole -n '__fish_use_subcommand' -s v -l version -d 'Show version'
complete -c lgl-luciole -n '__fish_use_subcommand' -a completions -d 'Print shell completions'
complete -c lgl-luciole -n '__fish_seen_subcommand_from completions' -a 'bash zsh fish'
complete -c lgl-luciole -n '__fish_use_subcommand' -a config -d 'Configuration commands'
complete -c lgl-luciole -n '__fish_seen_subcommand_from config; and not __fish_seen_subcommand_from validate' -a validate -d 'Validate a TOML file'
complete -c lgl-luciole -n '__fish_seen_subcommand_from config; and __fish_seen_subcommand_from validate' -F
