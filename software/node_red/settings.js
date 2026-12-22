/* Node-RED's settings. Editor and dashboard have the same user and password. */
const { hashSync } = require("bcryptjs");

const user = "greenhouse";
const password = hashSync(process.env.DASHBOARD_PASSWORD);

module.exports = {
    flowFilePretty: true,           /* flows.json with line breaks, so that git shows changes */

    /* flows_cred.json stays readable. It only contains the name of the variable with the
     * password, not the password. Do not type a real password into the editor. */
    credentialSecret: false,

    /* The editor: http://localhost:1880 */
    adminAuth: {
        type: "credentials",
        users: [{ username: user, password: password, permissions: "*" }],
    },

    /* The dashboard: http://localhost:1880/dashboard */
    httpNodeAuth: { user: user, pass: password },
};
